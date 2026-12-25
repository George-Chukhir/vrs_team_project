#include "vl53l1.h"

#include "gpio.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"

enum
{
    SENSOR_DEFAULT_ADDR = 0x29,
    SENSOR_MODEL_ID = 0xEA
};

static const struct
{
    GPIO_TypeDef *port;
    uint32_t pin;
    uint8_t address;
    const char *label;
} sensors[] =
{
    {XSDN1_GPIO_Port, XSDN1_Pin, 0x30, "Cell 1"},
    {XSDN2_GPIO_Port, XSDN2_Pin, 0x31, "Cell 2"}
};

static int Sensor_Wait(uint32_t flag)
{
    uint32_t start = TIM6_GetTick();

    while (!(I2C1->ISR & flag))
    {
        if ((I2C1->ISR & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO)) ||
            TIM6_GetTick() - start >= 10U)
            return 0;
    }

    return 1;
}

static int Sensor_TransferError(void)
{
    LL_I2C_Disable(I2C1);
    TIM6_Delay(1);

    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF |
                I2C_ICR_BERRCF | I2C_ICR_ARLOCF;
    LL_I2C_Enable(I2C1);

    return -1;
}

static int Sensor_ReadID(uint8_t address)
{
    const uint32_t addr = address << 1;

    if (LL_I2C_IsActiveFlag_BUSY(I2C1))
        return -1;

    LL_I2C_HandleTransfer(I2C1, addr, LL_I2C_ADDRSLAVE_7BIT, 2,
                          LL_I2C_MODE_SOFTEND, LL_I2C_GENERATE_START_WRITE);

    if (!Sensor_Wait(I2C_ISR_TXIS))
        return Sensor_TransferError();

    LL_I2C_TransmitData8(I2C1, 0x01);

    if (!Sensor_Wait(I2C_ISR_TXIS))
        return Sensor_TransferError();

    LL_I2C_TransmitData8(I2C1, 0x0F);

    if (!Sensor_Wait(I2C_ISR_TC))
        return Sensor_TransferError();

    LL_I2C_HandleTransfer(I2C1, addr, LL_I2C_ADDRSLAVE_7BIT, 1,
                          LL_I2C_MODE_AUTOEND, LL_I2C_GENERATE_START_READ);

    if (!Sensor_Wait(I2C_ISR_RXNE))
        return Sensor_TransferError();

    int id = LL_I2C_ReceiveData8(I2C1);

    if (!Sensor_Wait(I2C_ISR_STOPF))
        return Sensor_TransferError();

    LL_I2C_ClearFlag_STOP(I2C1);

    return id;
}

static int Sensor_SetAddress(uint8_t address)
{
    // VL53L1 I2C_SLAVE__DEVICE_ADDRESS (0x0001) resets on shutdown
    if (LL_I2C_IsActiveFlag_BUSY(I2C1))
        return -1;

    LL_I2C_HandleTransfer(I2C1, SENSOR_DEFAULT_ADDR << 1, LL_I2C_ADDRSLAVE_7BIT,
                          3, LL_I2C_MODE_AUTOEND, LL_I2C_GENERATE_START_WRITE);

    const uint8_t bytes[] = {0x00, 0x01, address};

    for (unsigned i = 0; i < sizeof bytes; ++i)
    {
        if (!Sensor_Wait(I2C_ISR_TXIS))
            return Sensor_TransferError();

        LL_I2C_TransmitData8(I2C1, bytes[i]);
    }

    if (!Sensor_Wait(I2C_ISR_STOPF) || (I2C1->ISR & I2C_ISR_NACKF))
        return Sensor_TransferError();

    LL_I2C_ClearFlag_STOP(I2C1);

    return 0;
}

void VL53L1_InitAddresses(void)
{
    // MX_GPIO_Init holds both sensors and the two spare outputs low
    TIM6_Delay(5);

    if (Sensor_ReadID(SENSOR_DEFAULT_ADDR) >= 0)
    {
        USART2_Print("Unexpected reply at 0x29 with sensors off. Check XSDN wiring.\r\n");
        return;
    }

    for (unsigned i = 0; i < sizeof sensors / sizeof sensors[0]; ++i)
    {
        LL_GPIO_SetOutputPin(sensors[i].port, sensors[i].pin);
        TIM6_Delay(20);

        if (Sensor_ReadID(SENSOR_DEFAULT_ADDR) != SENSOR_MODEL_ID ||
            Sensor_SetAddress(sensors[i].address) != 0 ||
            Sensor_ReadID(sensors[i].address) != SENSOR_MODEL_ID)
        {
            // isolate failures before waking another device at 0x29
            LL_GPIO_ResetOutputPin(sensors[i].port, sensors[i].pin);
            TIM6_Delay(5);

            USART2_Print(sensors[i].label);
            USART2_Print(" initialization failed, held in shutdown\r\n");
        }
    }
}

void VL53L1_CheckSensors(void)
{
    for (unsigned i = 0; i < sizeof sensors / sizeof sensors[0]; ++i)
    {
        int id = Sensor_ReadID(sensors[i].address);

        USART2_Print(sensors[i].label);
        USART2_Print(" [0x");
        USART2_PrintHex8(sensors[i].address);

        if (id < 0)
            USART2_Print("] FAIL - I2C error or no response\r\n");
        else
        {
            USART2_Print(id == SENSOR_MODEL_ID
                         ? "] PASS - ID "
                         : "] FAIL - unexpected ID ");
            USART2_PrintHex8(id);
            USART2_Print("\r\n");
        }
    }
}
