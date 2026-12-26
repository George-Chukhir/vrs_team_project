#include "vl53l1.h"

#include <stdbool.h>

#include "distance_filter.h"
#include "occupancy.h"
#include "gpio.h"
#include "VL53L1X_api.h"
#include "tim.h"
#include "usart.h"

enum
{
    SENSOR_DEFAULT_ADDR = 0x29,
    SENSOR_MODEL_ID = 0xEA,
    SHORT_DISTANCE_MODE = 1,
    TIMING_BUDGET_MS = 50,
    MEASUREMENT_INTERVAL_MS = 100,
    BOOT_TIMEOUT_MS = 100,
    RESULT_TIMEOUT_MS = 300,
    POLL_INTERVAL_MS = 10
};

static struct
{
    GPIO_TypeDef *port;
    uint32_t pin;
    uint8_t address;
    const char *label;
    bool addressed;
    uint32_t lastResultTick;
    DistanceFilter filter;
} sensors[] =
{
    {.port = XSDN1_GPIO_Port, .pin = XSDN1_Pin, .address = 0x30, .label = "Cell 1"},
    {.port = XSDN2_GPIO_Port, .pin = XSDN2_Pin, .address = 0x31, .label = "Cell 2"},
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

static bool Sensor_WaitForBoot(uint16_t dev)
{
    uint32_t start = TIM6_GetTick();

    do
    {
        uint8_t state = 0;

        if (VL53L1X_BootState(dev, &state) == VL53L1X_ERROR_NONE && (state & 1U))
            return true;

        TIM6_Delay(2);
    } while (TIM6_GetTick() - start < BOOT_TIMEOUT_MS);

    return false;
}

void VL53L1_InitAddresses(void)
{
    // MX_GPIO_Init holds both sensors and the two spare outputs low
    TIM6_Delay(5);

    if (Sensor_ReadID(SENSOR_DEFAULT_ADDR) >= 0)
    {
        if (!VL53L1_PLOT_CELL)
            USART2_Print("Unexpected reply at 0x29 with sensors off. Check XSDN wiring.\r\n");
        return;
    }

    for (unsigned i = 0; i < sizeof sensors / sizeof sensors[0]; ++i)
    {
        LL_GPIO_SetOutputPin(sensors[i].port, sensors[i].pin);
        TIM6_Delay(2);

        if (!Sensor_WaitForBoot(SENSOR_DEFAULT_ADDR << 1) ||
            Sensor_ReadID(SENSOR_DEFAULT_ADDR) != SENSOR_MODEL_ID ||
            Sensor_SetAddress(sensors[i].address) != 0 ||
            Sensor_ReadID(sensors[i].address) != SENSOR_MODEL_ID)
        {
            // isolate failures before waking another device at 0x29
            LL_GPIO_ResetOutputPin(sensors[i].port, sensors[i].pin);
            TIM6_Delay(5);

            if (!VL53L1_PLOT_CELL)
            {
                USART2_Print(sensors[i].label);
                USART2_Print(" initialization failed, held in shutdown\r\n");
            }
            continue;
        }

        sensors[i].addressed = true;
    }
}

static const char *Sensor_StartRanging(uint16_t dev)
{
    if (VL53L1X_SensorInit(dev) != VL53L1X_ERROR_NONE)
        return "sensor initialization";

    if (VL53L1X_SetDistanceMode(dev, SHORT_DISTANCE_MODE) != VL53L1X_ERROR_NONE)
        return "short distance mode";

    if (VL53L1X_SetTimingBudgetInMs(dev, TIMING_BUDGET_MS) != VL53L1X_ERROR_NONE)
        return "timing budget";

    if (VL53L1X_SetInterMeasurementInMs(dev, MEASUREMENT_INTERVAL_MS) != VL53L1X_ERROR_NONE)
        return "measurement interval";

    if (VL53L1X_StartRanging(dev) != VL53L1X_ERROR_NONE)
        return "start command";

    uint32_t start = TIM6_GetTick();

    while (TIM6_GetTick() - start < RESULT_TIMEOUT_MS)
    {
        uint8_t ready = 0;

        if (VL53L1X_CheckForDataReady(dev, &ready) != VL53L1X_ERROR_NONE)
            return "data-ready check";

        if (ready)
            return NULL;

        TIM6_Delay(2);
    }

    return "first result timeout";
}

void VL53L1_InitRanging(void)
{
    for (unsigned i = 0; i < sizeof sensors / sizeof sensors[0]; ++i)
    {
        if (!sensors[i].addressed)
            continue;

        const char *error = Sensor_StartRanging(sensors[i].address << 1);

        if (error)
        {
            LL_GPIO_ResetOutputPin(sensors[i].port, sensors[i].pin);
            sensors[i].addressed = false;

            if (!VL53L1_PLOT_CELL)
            {
                USART2_Print(sensors[i].label);
                USART2_Print(" ranging failed at ");
                USART2_Print(error);
                USART2_Print(", held in shutdown\r\n");
            }
        }
        else
        {
            sensors[i].lastResultTick = TIM6_GetTick();
            if (!VL53L1_PLOT_CELL)
            {
                USART2_Print(sensors[i].label);
                USART2_Print(" ranging started, first result ready\r\n");
            }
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

static const char *OccupancyLabel(uint8_t cell)
{
    switch (Occupancy_GetState(cell))
    {
        case OCCUPANCY_FREE:   return "FREE";
        case OCCUPANCY_LOADED: return "LOADED";
        default:               return "UNKNOWN";
    }
}

void VL53L1_Process(void)
{
    static uint32_t lastPoll;
    uint32_t now = TIM6_GetTick();

    if (now - lastPoll < POLL_INTERVAL_MS)
        return;

    lastPoll = now;
    Occupancy_Expire(now);

    for (unsigned i = 0; i < sizeof sensors / sizeof sensors[0]; ++i)
    {
        if (!sensors[i].addressed)
            continue;

        uint16_t dev = sensors[i].address << 1;
        uint8_t ready = 0;
        VL53L1X_Result_t result;
        const char *error = NULL;

        if (VL53L1X_CheckForDataReady(dev, &ready) != VL53L1X_ERROR_NONE)
            error = "I2C ready check failed";
        else if (!ready)
        {
            if (now - sensors[i].lastResultTick < RESULT_TIMEOUT_MS)
                continue;

            error = "waiting for data";
        }
        else if (VL53L1X_GetResult(dev, &result) != VL53L1X_ERROR_NONE)
            error = "I2C result read failed";
        else if (VL53L1X_ClearInterrupt(dev) != VL53L1X_ERROR_NONE)
            error = "I2C interrupt clear failed";

        uint8_t cell = i + 1U;
        bool valid = !error && result.Status == 0;

        if (!valid)
            Occupancy_InvalidSample(cell);

        if (error && now - sensors[i].lastResultTick < RESULT_TIMEOUT_MS)
            continue;

        sensors[i].lastResultTick = now;

        uint16_t filtered = 0;

        if (valid)
        {
            filtered = DistanceFilter_Update(&sensors[i].filter, result.Distance, now);
            Occupancy_Update(cell, filtered, now);
        }

        if (VL53L1_PLOT_CELL)
        {
            if (valid && cell == VL53L1_PLOT_CELL)
            {
                USART2_PrintUint(result.Distance);
                USART2_Print(",");
                USART2_PrintUint(filtered);
                USART2_Print("\r\n");
            }
            continue;
        }

        USART2_Print(sensors[i].label);
        USART2_Print(": ");

        if (error)
        {
            USART2_Print(error);
        }
        else if (result.Status != 0)
        {
            USART2_Print("invalid range, status ");
            USART2_PrintUint(result.Status);
        }
        else
        {
            USART2_PrintUint(result.Distance);
            USART2_Print(" mm, median ");
            USART2_PrintUint(filtered);
            USART2_Print(" mm");
        }

        USART2_Print(", state=");
        USART2_Print(OccupancyLabel(cell));
        USART2_Print("\r\n");
    }
}
