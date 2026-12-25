#ifndef VL53L1_H
#define VL53L1_H

#ifdef __cplusplus
extern "C" {
#endif

// Call once after GPIO, I2C1, USART2 and TIM6 are running, with both XSDN pins low.
void VL53L1_InitAddresses(void);

// Read both model IDs and report the results over USART2.
void VL53L1_CheckSensors(void);

#ifdef __cplusplus
}
#endif

#endif
