#include "vl53l1_platform.h"

#include "i2c.h"
#include "tim.h"

#include <stdbool.h>

enum
{
    BYTE_TIMEOUT_MS = 10,
    MAX_CHUNK = 255
};

static bool WaitForFlag(uint32_t flag)
{
    uint32_t start = TIM6_GetTick();

    for (;;)
    {
        uint32_t status = I2C1->ISR;

        if (status & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR))
            return false;

        if (status & flag)
            return true;

        if ((status & I2C_ISR_STOPF) || TIM6_GetTick() - start >= BYTE_TIMEOUT_MS)
            return false;
    }
}

static int8_t AbortTransfer(void)
{
    LL_I2C_Disable(I2C1);
    TIM6_Delay(1);
    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF | I2C_ICR_BERRCF |
                I2C_ICR_ARLOCF | I2C_ICR_OVRCF;
    LL_I2C_Enable(I2C1);

    return -1;
}

static int8_t Transfer(uint16_t dev, uint16_t index, uint8_t *data,
                       uint32_t count, bool read)
{
    // ST's dev parameter is already shifted left by one bit
    if (dev > 0xFEU || (dev & 1U) || !data || !count || count > 0x10000U - index)
        return -1;

    if (LL_I2C_IsActiveFlag_BUSY(I2C1))
        return -1;

    LL_I2C_HandleTransfer(I2C1, dev, LL_I2C_ADDRSLAVE_7BIT, 2,
                          read ? LL_I2C_MODE_SOFTEND : LL_I2C_MODE_RELOAD,
                          LL_I2C_GENERATE_START_WRITE);

    if (!WaitForFlag(I2C_ISR_TXIS))
        return AbortTransfer();
    LL_I2C_TransmitData8(I2C1, (uint8_t)(index >> 8));

    if (!WaitForFlag(I2C_ISR_TXIS))
        return AbortTransfer();
    LL_I2C_TransmitData8(I2C1, (uint8_t)index);

    uint32_t ready = read ? I2C_ISR_TC : I2C_ISR_TCR;
    uint32_t request = read ? LL_I2C_GENERATE_START_READ : LL_I2C_GENERATE_NOSTARTSTOP;

    // NBYTES is 8 bits, reload longer transfers without releasing the bus
    while (count)
    {
        if (!WaitForFlag(ready))
            return AbortTransfer();

        uint32_t chunk = count > MAX_CHUNK ? MAX_CHUNK : count;
        count -= chunk;

        LL_I2C_HandleTransfer(I2C1, dev, LL_I2C_ADDRSLAVE_7BIT, chunk,
                              count ? LL_I2C_MODE_RELOAD : LL_I2C_MODE_AUTOEND,
                              request);

        for (uint32_t i = 0; i < chunk; ++i)
        {
            if (!WaitForFlag(read ? I2C_ISR_RXNE : I2C_ISR_TXIS))
                return AbortTransfer();

            if (read)
                *data++ = LL_I2C_ReceiveData8(I2C1);
            else
                LL_I2C_TransmitData8(I2C1, *data++);
        }

        ready = I2C_ISR_TCR;
        request = LL_I2C_GENERATE_NOSTARTSTOP;
    }

    if (!WaitForFlag(I2C_ISR_STOPF))
        return AbortTransfer();

    LL_I2C_ClearFlag_STOP(I2C1);
    return 0;
}

int8_t VL53L1_WriteMulti(uint16_t dev, uint16_t index, uint8_t *data, uint32_t count)
{
    return Transfer(dev, index, data, count, false);
}

int8_t VL53L1_ReadMulti(uint16_t dev, uint16_t index, uint8_t *data, uint32_t count)
{
    return Transfer(dev, index, data, count, true);
}

int8_t VL53L1_WrByte(uint16_t dev, uint16_t index, uint8_t data)
{
    return VL53L1_WriteMulti(dev, index, &data, 1);
}

int8_t VL53L1_WrWord(uint16_t dev, uint16_t index, uint16_t data)
{
    uint8_t bytes[] = {data >> 8, data};
    return VL53L1_WriteMulti(dev, index, bytes, sizeof bytes);
}

int8_t VL53L1_WrDWord(uint16_t dev, uint16_t index, uint32_t data)
{
    uint8_t bytes[] = {data >> 24, data >> 16, data >> 8, data};
    return VL53L1_WriteMulti(dev, index, bytes, sizeof bytes);
}

int8_t VL53L1_RdByte(uint16_t dev, uint16_t index, uint8_t *data)
{
    return VL53L1_ReadMulti(dev, index, data, 1);
}

int8_t VL53L1_RdWord(uint16_t dev, uint16_t index, uint16_t *data)
{
    uint8_t bytes[2];

    if (!data || VL53L1_ReadMulti(dev, index, bytes, sizeof bytes))
        return -1;

    *data = ((uint16_t)bytes[0] << 8) | bytes[1];
    return 0;
}

int8_t VL53L1_RdDWord(uint16_t dev, uint16_t index, uint32_t *data)
{
    uint8_t bytes[4];

    if (!data || VL53L1_ReadMulti(dev, index, bytes, sizeof bytes))
        return -1;

    *data = ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) |
            ((uint32_t)bytes[2] << 8) | bytes[3];
    return 0;
}

int8_t VL53L1_WaitMs(uint16_t dev, int32_t wait_ms)
{
    (void)dev;

    if (wait_ms < 0)
        return -1;

    TIM6_Delay((uint32_t)wait_ms);
    return 0;
}
