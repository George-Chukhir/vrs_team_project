#ifndef VL53L1_H
#define VL53L1_H

// 0 for text diagnostics, 1 or 2 for SerialPlot raw, median(mm) for that cell
#ifndef VL53L1_PLOT_CELL
#define VL53L1_PLOT_CELL 1
#endif

#if VL53L1_PLOT_CELL < 0 || VL53L1_PLOT_CELL > 2
#error "VL53L1_PLOT_CELL must be 0, 1 or 2"
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Call once after GPIO, I2C1, USART2 and TIM6 are running, with both XSDN pins low.
void VL53L1_InitAddresses(void);

// Call once after address assignment. Waits for each sensor's first result.
void VL53L1_InitRanging(void);

// Call from the main loop to consume ready measurements and print distances.
void VL53L1_Process(void);

// Read both model IDs and report the results over USART2.
void VL53L1_CheckSensors(void);

#ifdef __cplusplus
}
#endif

#endif
