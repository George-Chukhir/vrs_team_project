# VL53L1X Ultra Lite Driver

Source: STSW-IMG009 v3.5.5. The API source and header come from
`API/core`, the platform and type headers from `API/platform`, and the
license from `API/LICENSE.txt`. The optional calibration module is omitted.

CubeIDE compiles the source in both Debug and Release. The application still
uses `Core/Src/vl53l1.c` for two-sensor diagnostics. Before calling the
ranging API, implement the functions declared in `vl53l1_platform.h` using
I2C1 and TIM6. The supplied platform C file contains only placeholders.

The application stores 7-bit addresses. The ULD's `VL53L1X_SetI2CAddress`
expects the new address shifted left by one bit. Verify ranging on the
VL53L1-SATEL hardware before relying on this VL53L1X driver.
