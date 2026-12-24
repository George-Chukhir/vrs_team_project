# Hardware configuration (CubeMX, LL)

Target board: **NUCLEO-F303K8** (STM32F303K8T6, LQFP32, Arduino Nano layout).
All peripherals are generated with **LL drivers**.

## Pin map

| Function | Peripheral / mode | Pin (Nucleo label) | User label | Settings |
|---|---|---|---|---|
| UART to PC | USART2 async | PA2 TX, PA15 RX (ST-LINK VCP) | – | 115200 8N1, RX interrupt |
| M24SR SCL | I2C1 | PB6 (D5) | – | 100 kHz Standard (400 kHz later), analog filter on |
| M24SR SDA | I2C1 | PB7 (D4) | – | 7-bit address 0x56 (0xAC write) |
| M24SR GPO | GPIO_EXTI8 | PA8 (D9) | `NFC_GPO` | Falling edge, pull-up (open-drain, active low) |
| M24SR RF_DISABLE | GPIO_Output | PA7 (A6) | `RF_DISABLE` | Push-pull, initial Low (RF on), optional |
| IR cell 1 | GPIO_Input | PA0 (A0) | `IR1` | Pull-up |
| IR cell 2 | GPIO_Input | PA3 (A2) | `IR2` | Pull-up |
| Door button cell 1 | GPIO_Input (or EXTI11) | PA11 (D10) | `BTN1` | Pull-up, button to GND (pressed = closed) |
| Door button cell 2 | GPIO_Input (or EXTI12) | PA12 (D2) | `BTN2` | Pull-up, button to GND (pressed = closed) |
| LED cell 1 – door / access (green) | GPIO_Output | PA9 (D1) | `LED1_G` | Push-pull, low speed |
| LED cell 1 – occupancy (red) | GPIO_Output | PA10 (D0) | `LED1_R` | Push-pull, low speed |
| LED cell 2 – door / access (green) | GPIO_Output | PB0 (D3) | `LED2_G` | Push-pull, low speed |
| LED cell 2 – occupancy (red) | GPIO_Output | PB1 (D6) | `LED2_R` | Push-pull, low speed |
| Status / heartbeat | GPIO_Output | PB3 (on-board LD3) | `STATUS` | Optional |
| Debug | SYS Serial Wire | PA13 SWDIO, PA14 SWCLK | – | Reserved |

IR sensors use analog-capable pins (A0, A2) so they can be switched to ADC inputs later without rewiring.

### Pins that must stay unconfigured

- **PA5, PA6 (A4/A5)**: shorted to PB7/PB6 by solder bridges SB16/SB18 on the Nucleo-32. Using them would break I2C.
- **PF0, PF1 (D7/D8)**: tied to the ST-LINK MCO / oscillator.

## Clock (RCC)

- HSI 8 MHz → PLL source HSI/2 → ×16 → **SYSCLK 64 MHz**
- AHB /1, **APB1 /2** (32 MHz, max 36 MHz), APB2 /1
- APB1 timer clock = 64 MHz
- I2C1 clock source: HSI or SYSCLK (CubeMX computes the TIMING value)

## TIM6 – 1 ms tick (optional)

Prescaler 63, Period 999, update interrupt enabled. Used for door button debouncing,
IR sampling/filtering, unlock LED blinking and I2C timeouts.

## NVIC priorities

| Interrupt | Source | Priority |
|---|---|---|
| USART2 global | PC commands (RX) | 1 |
| EXTI9_5 | M24SR GPO (PA8) | 2 |
| TIM6_DAC | 1 ms tick | 3 |
| EXTI15_10 | Door buttons (only if EXTI used) | 3 |

I2C1 interrupts stay disabled – M24SR communication is done by polling.

## Wiring notes

- **IR modules → 3.3 V supply, not 5 V.** PA0 and PA3 are not 5 V tolerant; a 5 V-powered module
  would drive 5 V into them. FC-51 style modules work at 3.3 V.
- **I2C pull-ups:** if the MB1161 board has none on SDA/SCL, add 4.7 kΩ to 3.3 V.
- **M24SR board on breadboard:** connect 3V3, GND, SDA, SCL, GPO, RF_DIS (optional).
- **Door buttons:** physical button placed on the edge of each cell, wired between the MCU pin
  and GND (internal pull-up → pressed button reads Low = door closed; released reads High = door open).
- **LEDs:** MCU pin → 150–510 Ω resistor → LED anode, cathode to GND.
  - **Door / access LED (`LED1_G`, `LED2_G`):** OFF = door closed (button pressed), solid ON = door open (button released), blinking = unlocked via NFC (waiting for user to open).
  - **Occupancy LED (`LED1_R`, `LED2_R`):** OFF = free, solid ON = loaded (IR sensor triggered).

Unconnected inputs are harmless: they read High thanks to internal pull-ups.
