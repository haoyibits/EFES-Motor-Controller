/**
 ******************************************************************************
 * @file           : i2c.c
 * @brief          : STM32F4 register-level I2C master driver implementation
 ******************************************************************************
 */

#include <stddef.h>

#include "gpio.h"
#include "i2c.h"
#include "rcc.h"

/* Bus-error flags in SR1 that abort an in-progress transaction */
#define I2C_ERROR_FLAGS (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_AF | \
                         I2C_SR1_OVR | I2C_SR1_PECERR | I2C_SR1_TIMEOUT | \
                         I2C_SR1_SMBALERT)

/* Per-instance state needed to redo pin/peripheral setup during bus
 * recovery: i2c_recover_bus() has to reconfigure SCL/SDA as plain GPIO and
 * later restore both the AF routing and the original i2c_init() settings,
 * so those are cached here the first time each instance is configured. */
typedef struct {
    GPIO_TypeDef *gpio;
    uint8_t scl_pin;
    uint8_t sda_pin;
    uint8_t alternate_function;
    I2C_InitTypeDef init;
    uint8_t pins_configured;
    uint8_t peripheral_configured;
} I2C_Context;

static I2C_Context i2c_contexts[3];

/* Map an I2C instance pointer to its context slot; -1 if not I2C1/2/3 */
static int8_t i2c_instance_index(I2C_TypeDef *i2c)
{
    if (i2c == I2C1) return 0;
    if (i2c == I2C2) return 1;
    if (i2c == I2C3) return 2;
    return -1;
}

static uint8_t i2c_instance_valid(I2C_TypeDef *i2c)
{
    return (i2c_instance_index(i2c) >= 0) ? 1U : 0U;
}

/* Crude busy-wait between manual SCL/SDA toggles during bus recovery.
 * The delay only needs to be a few microseconds; exact timing isn't
 * critical since the recovering side is the bus master. */
static void i2c_recovery_delay(void)
{
    for (volatile uint32_t delay = 512U; delay > 0U; --delay) {
        __NOP();
    }
}

/* ADDR is cleared by reading SR1 then SR2, per the reference manual's
 * event sequence for master mode; the values themselves are unused here. */
static void i2c_clear_addr(I2C_TypeDef *i2c)
{
    volatile uint32_t clear = i2c->SR1;
    clear = i2c->SR2;
    (void)clear;
}

static void i2c_clear_errors(I2C_TypeDef *i2c)
{
    i2c->SR1 &= ~I2C_ERROR_FLAGS;
}

/* Bail out of a transaction that failed partway through: send STOP only if
 * we're still bus master (a bus error can already have released it),
 * restore the default POS/ACK state, and clear any latched error flags. */
static void i2c_abort(I2C_TypeDef *i2c)
{
    if ((i2c->SR2 & I2C_SR2_MSL) != 0U) {
        i2c->CR1 |= I2C_CR1_STOP;
    }
    i2c->CR1 &= ~I2C_CR1_POS;
    i2c->CR1 |= I2C_CR1_ACK;
    i2c_clear_errors(i2c);
}

/* Poll SR1 until every bit in `flags` is set, or until a bus error or
 * timeout occurs first. `timeout` counts poll iterations, not time. */
static DriverStatus i2c_wait_sr1(I2C_TypeDef *i2c, uint32_t flags,
                                 uint32_t timeout)
{
    while (timeout > 0U) {
        uint32_t sr1 = i2c->SR1;
        if ((sr1 & I2C_ERROR_FLAGS) != 0U) {
            return DRIVER_STATUS_IO_ERROR;
        }
        if ((sr1 & flags) == flags) {
            return DRIVER_STATUS_OK;
        }
        --timeout;
    }
    return DRIVER_STATUS_TIMEOUT;
}

static DriverStatus i2c_wait_bus_idle(I2C_TypeDef *i2c, uint32_t timeout)
{
    while (timeout > 0U) {
        if ((i2c->SR2 & I2C_SR2_BUSY) == 0U) {
            return DRIVER_STATUS_OK;
        }
        --timeout;
    }
    return DRIVER_STATUS_BUSY;
}

/* Issue START, wait for the start-bit event, then send the 7-bit address
 * with the R/W bit and wait for the slave to ACK it (ADDR event). Shared
 * by write/read/is_ready since they all begin the same way. */
static DriverStatus i2c_start_and_address(I2C_TypeDef *i2c,
                                          uint8_t device_address,
                                          uint8_t read,
                                          uint32_t timeout)
{
    i2c_clear_errors(i2c);
    i2c->CR1 |= I2C_CR1_START;
    DriverStatus status = i2c_wait_sr1(i2c, I2C_SR1_SB, timeout);
    if (status != DRIVER_STATUS_OK) {
        return status;
    }

    i2c->DR = ((uint32_t)device_address << 1) | (read ? 1U : 0U);
    return i2c_wait_sr1(i2c, I2C_SR1_ADDR, timeout);
}

DriverStatus i2c_init(I2C_TypeDef *i2c, const I2C_InitTypeDef *init)
{
    if ((!i2c_instance_valid(i2c)) || (init == NULL) ||
        (init->ClockSpeed == 0U) ||
        (init->ClockSpeed > I2C_CLOCKSPEED_400KHZ)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }

    uint32_t pclk1 = rcc_get_pclk1_freq();
    uint32_t freq_mhz = pclk1 / 1000000U;
    if ((freq_mhz < 2U) || (freq_mhz > 50U)) {
        return DRIVER_STATUS_OUT_OF_RANGE;
    }

    /* Disable, then software-reset the peripheral before reconfiguring it */
    i2c->CR1 &= ~I2C_CR1_PE;
    i2c->CR1 = I2C_CR1_SWRST;
    i2c->CR1 = 0U;
    i2c->CR2 = freq_mhz & I2C_CR2_FREQ; /* Tell the peripheral its APB1 clock in MHz */
    i2c->CCR = 0U;

    if (init->ClockSpeed <= I2C_CLOCKSPEED_100KHZ) {
        /* Standard mode: CCR = Tscl / (2 * Tpclk1), clamped to the minimum
         * the peripheral accepts; rise time is one APB1 clock period. */
        uint32_t ccr = pclk1 / (init->ClockSpeed * 2U);
        if (ccr < 4U) {
            ccr = 4U;
        }
        i2c->CCR = ccr;
        i2c->TRISE = freq_mhz + 1U;
    } else {
        /* Fast mode: divisor depends on the requested duty cycle (2 vs
         * 16/9); max rise time for fast mode is 300ns per the datasheet. */
        uint32_t divisor = (init->DutyCycle == I2C_DUTYCYCLE_16_9) ? 25U : 3U;
        uint32_t ccr = pclk1 / (init->ClockSpeed * divisor);
        if (ccr == 0U) {
            ccr = 1U;
        }
        i2c->CCR = I2C_CCR_FS | init->DutyCycle | ccr;
        i2c->TRISE = ((freq_mhz * 300U) / 1000U) + 1U;
    }

    i2c->OAR1 = (1U << 14); /* Bit 14 must be kept at 1 per the reference manual */
    i2c->CR1 = I2C_CR1_PE | I2C_CR1_ACK;

    I2C_Context *context = &i2c_contexts[i2c_instance_index(i2c)];
    context->init = *init;
    context->peripheral_configured = 1U;
    return DRIVER_STATUS_OK;
}

DriverStatus i2c_gpio_init(I2C_TypeDef *i2c, GPIO_TypeDef *gpio,
                           uint8_t scl_pin, uint8_t sda_pin)
{
    if ((!i2c_instance_valid(i2c)) || (gpio == NULL) ||
        (scl_pin >= 16U) || (sda_pin >= 16U)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }

    /* I2C1/I2C2 use AF4, I2C3 uses AF9 on the STM32F407 pin mapping */
    uint8_t alternate_function = (i2c == I2C3) ? 9U : 4U;
    gpio_init(gpio, scl_pin, GPIO_MODE_AF, GPIO_OTYPE_OD,
              GPIO_SPEED_HIGH, GPIO_PULLUP);
    gpio_set_af(gpio, scl_pin, alternate_function);
    gpio_init(gpio, sda_pin, GPIO_MODE_AF, GPIO_OTYPE_OD,
              GPIO_SPEED_HIGH, GPIO_PULLUP);
    gpio_set_af(gpio, sda_pin, alternate_function);

    I2C_Context *context = &i2c_contexts[i2c_instance_index(i2c)];
    context->gpio = gpio;
    context->scl_pin = scl_pin;
    context->sda_pin = sda_pin;
    context->alternate_function = alternate_function;
    context->pins_configured = 1U;
    return DRIVER_STATUS_OK;
}

DriverStatus i2c_recover_bus(I2C_TypeDef *i2c)
{
    int8_t index = i2c_instance_index(i2c);
    if (index < 0) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }
    I2C_Context *context = &i2c_contexts[index];
    if ((context->pins_configured == 0U) ||
        (context->peripheral_configured == 0U)) {
        return DRIVER_STATUS_NOT_READY;
    }

    /* Disable the peripheral and take manual control of SCL/SDA as
     * open-drain outputs so we can bit-bang a recovery sequence. */
    i2c->CR1 &= ~I2C_CR1_PE;
    gpio_init(context->gpio, context->scl_pin, GPIO_MODE_OUTPUT,
              GPIO_OTYPE_OD, GPIO_SPEED_HIGH, GPIO_PULLUP);
    gpio_init(context->gpio, context->sda_pin, GPIO_MODE_OUTPUT,
              GPIO_OTYPE_OD, GPIO_SPEED_HIGH, GPIO_PULLUP);
    gpio_write(context->gpio, context->sda_pin, 1U);
    gpio_write(context->gpio, context->scl_pin, 1U);

    /* Pulse SCL 9 times: enough clocks for a slave stuck mid-byte holding
     * SDA low to finish clocking out its byte and release the bus. */
    for (uint8_t pulse = 0U; pulse < 9U; ++pulse) {
        gpio_write(context->gpio, context->scl_pin, 0U);
        i2c_recovery_delay();
        gpio_write(context->gpio, context->scl_pin, 1U);
        i2c_recovery_delay();
    }

    /* Manually generate a STOP condition (SDA rising while SCL is high) */
    gpio_write(context->gpio, context->sda_pin, 0U);
    i2c_recovery_delay();
    gpio_write(context->gpio, context->scl_pin, 1U);
    i2c_recovery_delay();
    gpio_write(context->gpio, context->sda_pin, 1U);
    i2c_recovery_delay();

    /* Hand SCL/SDA back to the I2C peripheral and reapply the last known
     * working configuration. */
    gpio_init(context->gpio, context->scl_pin, GPIO_MODE_AF, GPIO_OTYPE_OD,
              GPIO_SPEED_HIGH, GPIO_PULLUP);
    gpio_set_af(context->gpio, context->scl_pin,
                context->alternate_function);
    gpio_init(context->gpio, context->sda_pin, GPIO_MODE_AF, GPIO_OTYPE_OD,
              GPIO_SPEED_HIGH, GPIO_PULLUP);
    gpio_set_af(context->gpio, context->sda_pin,
                context->alternate_function);

    I2C_InitTypeDef saved_init = context->init;
    return i2c_init(i2c, &saved_init);
}

DriverStatus i2c_write(I2C_TypeDef *i2c, uint8_t device_address,
                       const uint8_t *data, uint16_t size,
                       uint32_t timeout)
{
    if ((!i2c_instance_valid(i2c)) || (data == NULL) || (size == 0U) ||
        (device_address > 0x7FU) || (timeout == 0U)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }

    /* A busy bus is recovered once (in case a previous transaction left a
     * slave stuck holding SDA low), then re-checked before giving up. */
    DriverStatus status = i2c_wait_bus_idle(i2c, timeout);
    if (status == DRIVER_STATUS_BUSY) {
        status = i2c_recover_bus(i2c);
        if (status == DRIVER_STATUS_OK) {
            status = i2c_wait_bus_idle(i2c, timeout);
        }
    }
    if (status == DRIVER_STATUS_OK) {
        status = i2c_start_and_address(i2c, device_address, 0U, timeout);
    }
    if (status != DRIVER_STATUS_OK) {
        i2c_abort(i2c);
        return status;
    }

    i2c_clear_addr(i2c);
    for (uint16_t i = 0U; i < size; ++i) {
        status = i2c_wait_sr1(i2c, I2C_SR1_TXE, timeout);
        if (status != DRIVER_STATUS_OK) {
            i2c_abort(i2c);
            return status;
        }
        i2c->DR = data[i];
    }

    /* Wait for the last byte to actually leave the shift register (BTF)
     * before issuing STOP, otherwise the final byte can get truncated. */
    status = i2c_wait_sr1(i2c, I2C_SR1_BTF, timeout);
    if (status != DRIVER_STATUS_OK) {
        i2c_abort(i2c);
        return status;
    }
    i2c->CR1 |= I2C_CR1_STOP;
    return DRIVER_STATUS_OK;
}

DriverStatus i2c_read(I2C_TypeDef *i2c, uint8_t device_address,
                      uint8_t *data, uint16_t size, uint32_t timeout)
{
    if ((!i2c_instance_valid(i2c)) || (data == NULL) || (size == 0U) ||
        (device_address > 0x7FU) || (timeout == 0U)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }

    DriverStatus status = i2c_wait_bus_idle(i2c, timeout);
    if (status == DRIVER_STATUS_BUSY) {
        status = i2c_recover_bus(i2c);
        if (status == DRIVER_STATUS_OK) {
            status = i2c_wait_bus_idle(i2c, timeout);
        }
    }
    if (status == DRIVER_STATUS_OK) {
        status = i2c_start_and_address(i2c, device_address, 1U, timeout);
    }
    if (status != DRIVER_STATUS_OK) {
        i2c_abort(i2c);
        return status;
    }

    /* The STM32F4 I2C peripheral needs a different NACK/STOP sequence for
     * 1-byte, 2-byte, and N-byte reads (RM0090 "Master receiver" and the
     * associated errata); getting the ACK/STOP timing wrong here causes an
     * extra byte to be clocked out or the transfer to hang. */
    if (size == 1U) {
        /* Single byte: NACK the only byte before clearing ADDR, so the
         * NACK is already armed when the address phase completes, then
         * request STOP and wait for the byte to arrive. */
        i2c->CR1 &= ~I2C_CR1_ACK;
        i2c_clear_addr(i2c);
        i2c->CR1 |= I2C_CR1_STOP;
        status = i2c_wait_sr1(i2c, I2C_SR1_RXNE, timeout);
        if (status == DRIVER_STATUS_OK) {
            data[0] = (uint8_t)i2c->DR;
        }
    } else if (size == 2U) {
        /* Two bytes: POS+NACK before clearing ADDR arms a NACK on the
         * *second* byte. Wait for BTF (both DR and the shift register
         * full) so STOP can be issued before reading DR twice back to
         * back; reading DR after STOP would let a spurious 3rd byte start. */
        i2c->CR1 |= I2C_CR1_POS;
        i2c->CR1 &= ~I2C_CR1_ACK;
        i2c_clear_addr(i2c);
        status = i2c_wait_sr1(i2c, I2C_SR1_BTF, timeout);
        if (status == DRIVER_STATUS_OK) {
            i2c->CR1 |= I2C_CR1_STOP;
            data[0] = (uint8_t)i2c->DR;
            data[1] = (uint8_t)i2c->DR;
        }
    } else {
        /* N>2 bytes: keep ACKing and draining RXNE normally until only the
         * last 3 bytes remain, then switch to the same close-out sequence
         * as the 2-byte case (NACK the last byte, STOP before draining DR)
         * to avoid clocking out a spurious extra byte at the end. */
        uint16_t index = 0U;
        uint16_t remaining = size;
        i2c->CR1 |= I2C_CR1_ACK;
        i2c_clear_addr(i2c);

        while ((remaining > 3U) && (status == DRIVER_STATUS_OK)) {
            status = i2c_wait_sr1(i2c, I2C_SR1_RXNE, timeout);
            if (status == DRIVER_STATUS_OK) {
                data[index++] = (uint8_t)i2c->DR;
                --remaining;
            }
        }

        if (status == DRIVER_STATUS_OK) {
            status = i2c_wait_sr1(i2c, I2C_SR1_BTF, timeout);
        }
        if (status == DRIVER_STATUS_OK) {
            /* NACK byte N-2 immediately after reading it, before BTF sets
             * again for the last two bytes still in DR/shift register. */
            i2c->CR1 &= ~I2C_CR1_ACK;
            data[index++] = (uint8_t)i2c->DR;
            --remaining;
            status = i2c_wait_sr1(i2c, I2C_SR1_BTF, timeout);
        }
        if (status == DRIVER_STATUS_OK) {
            /* Last two bytes: STOP first, then drain both without waiting
             * again, same reasoning as the 2-byte case above. */
            i2c->CR1 |= I2C_CR1_STOP;
            data[index++] = (uint8_t)i2c->DR;
            --remaining;
            data[index] = (uint8_t)i2c->DR;
            --remaining;
        }
        (void)remaining;
    }

    /* Restore POS/ACK to their default state for the next transaction */
    i2c->CR1 &= ~I2C_CR1_POS;
    i2c->CR1 |= I2C_CR1_ACK;
    if (status != DRIVER_STATUS_OK) {
        i2c_abort(i2c);
    }
    return status;
}

DriverStatus i2c_is_ready(I2C_TypeDef *i2c, uint8_t device_address,
                          uint8_t trials, uint32_t timeout)
{
    if ((!i2c_instance_valid(i2c)) || (device_address > 0x7FU) ||
        (trials == 0U) || (timeout == 0U)) {
        return DRIVER_STATUS_INVALID_ARGUMENT;
    }

    while (trials > 0U) {
        DriverStatus status = i2c_wait_bus_idle(i2c, timeout);
        if (status == DRIVER_STATUS_BUSY) {
            status = i2c_recover_bus(i2c);
            if (status == DRIVER_STATUS_OK) {
                status = i2c_wait_bus_idle(i2c, timeout);
            }
        }
        if (status == DRIVER_STATUS_OK) {
            status = i2c_start_and_address(i2c, device_address, 0U, timeout);
        }
        if (status == DRIVER_STATUS_OK) {
            /* Slave ACKed its address: it's present, no data exchange needed */
            i2c_clear_addr(i2c);
            i2c->CR1 |= I2C_CR1_STOP;
            return DRIVER_STATUS_OK;
        }
        i2c_abort(i2c);
        --trials;
    }
    return DRIVER_STATUS_NOT_READY;
}
