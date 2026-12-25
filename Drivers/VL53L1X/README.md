# VL53L1X Ultra Lite Driver

Source: STSW-IMG009 v3.5.5. The API source and header come from
`API/core`, the platform and type headers from `API/platform`, and the
license from `API/LICENSE.txt`. The optional calibration module is omitted.

The two-sensor diagnostics in `Core/Src/vl53l1.c` use the ULD to read IDs
and assign addresses. `Core/Src/vl53l1_platform.c` implements register
transfers on I2C1 and delays using TIM6. Call from foreground code after
TIM6 starts. Serialize access with other I2C1 users, including the NFC reader.

The application stores 7-bit addresses. Shift both the device address and
the new address left once when calling the ULD. The platform passes the
shifted device address directly to STM32 LL.
