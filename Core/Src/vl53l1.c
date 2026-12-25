#include "vl53l1.h"

#include "gpio.h"
#include "VL53L1X_api.h"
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

// keep the application addresses in 7-bit form and shift at the ULD boundary
static int Sensor_ReadID(uint8_t address)
{
    uint16_t id;

    if (VL53L1X_GetSensorId(address << 1, &id) != VL53L1X_ERROR_NONE)
        return -1;

    // the ULD reads both the model ID and module type
    return id >> 8;
}

static int Sensor_SetAddress(uint8_t address)
{
    return VL53L1X_SetI2CAddress(SENSOR_DEFAULT_ADDR << 1, address << 1);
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
