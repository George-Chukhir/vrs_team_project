# NFC User ID Reader Roadmap (M24SR → STM32F303K8)

Scope: Heorhii Chukhir's first milestone — reliable I2C data flow from the **ST MB1161-A (M24SR)** dynamic NFC tag to the **NUCLEO-F303K8 (STM32F303K8T6, LL drivers)**, triggered when a smartphone writes a user ID via the **NFC Tools** app.

Hardware reference: [`docs/hardware_config.md`](hardware_config.md).

---

## 1. End-to-End Data Flow

```text
Smartphone (NFC Tools: Write Text record, e.g. "USR_001")
    │  RF (ISO 14443-A / NFC Forum Type 4 Tag)
    ▼
M24SR EEPROM (NDEF file 0x0001 updated)
    │  GPO open-drain pulse LOW (MIP mode: RF NDEF write finished)
    ▼
STM32 PA8 (NFC_GPO, EXTI8 falling edge)
    │  EXTI9_5_IRQHandler sets volatile flag ONLY (no I2C inside ISR!)
    ▼
Main loop / NFC Reader state machine
    │  1. Poll GetI2CSession (0x26) until RF session closes & M24SR ACKs
    │  2. SelectApplication (AID D2760000850101)
    │  3. SelectFile (NDEF file 0x0001)
    │  4. ReadBinary offset 0x0000 (2 B -> NLEN) + offset 0x0002 (NLEN B)
    │  5. (Optional) Clear NDEF (UpdateBinary offset 0x0000 = 0x00, 0x00)
    │  6. Deselect (0xC2 0xE0 0xB4) — MANDATORY so phone RF works again!
    ▼
NDEF Text Parser
    │  Validates Type 'T' record, strips header & language code ("en")
    ▼
Clean user_id string (e.g. "USR_001") ──▶ USART2 (115200 8N1) to PC / debug terminal
```

### Recommended User ID Format in NFC Tools
In the **NFC Tools** app: **Write → Add a record → Text**.
- Keep the payload short ASCII (e.g. `USR_001`, `CUR_01`, or a numeric ID like `104829`), max **32–63 bytes**.
- NFC Tools writes a standard **NFC Forum Well-Known Text Record (`'T'`)**, UTF-8 encoded, with a 2-letter language code (usually `"en"`).
- **Important:** Do **not** rely on the M24SR's hardware UID to identify users — the M24SR is fixed inside the locker, so its UID never changes. The user's unique ID must come from the **NDEF payload written by the phone** (or later from a phone app / virtual card).

---

## 2. Where Each Piece Should Live (Architecture)

> **Rule of thumb:** `Core/Inc/i2c.h` and `Core/Src/i2c.c` are **CubeMX-generated** files. Put **only low-level I2C1 LL byte-transfer primitives** inside their `/* USER CODE BEGIN ... */` blocks. Keep M24SR protocol framing, NDEF parsing, and reader state machine in dedicated modules so CubeMX regeneration cannot break them and each layer stays testable on its own.

| Layer | Files | Responsibility |
|---|---|---|
| **0. Timebase & Debug UART** | `Core/Inc/tim.h`, `Core/Src/tim.c`<br>`Core/Inc/usart.h`, `Core/Src/usart.c`<br>`Core/Src/stm32f3xx_it.c` | Start `TIM6` 1 ms tick (`TIM6_GetTick()`) for non-blocking I2C timeouts & debounce; add a small blocking `USART2_Write()` / `USART2_Print()` helper for live diagnostics. |
| **1. I2C1 LL Bus Driver** | `Core/Inc/i2c.h`, `Core/Src/i2c.c` *(USER CODE blocks)* | Raw STM32F3 LL polling transfers: `I2C1_Write()`, `I2C1_Read()`, `I2C1_Probe()`, `I2C1_Recover()`. No M24SR knowledge here. |
| **2. M24SR Protocol Driver** | `Core/Inc/m24sr.h`, `Core/Src/m24sr.c` *(new)* | ISO 14443-4 I-Block framing (PCB toggle, CRC-16, `S(WTX)`), session tokens (`0x26`, `0x52`, `0xC2 0xE0 0xB4`), ISO 7816-4 APDUs (`SelectApplication`, `SelectFile`, `ReadBinary`, `UpdateBinary`, `Verify`), GPO setup (`0xE101`). |
| **3. NDEF Text Parser** | `Core/Inc/ndef.h`, `Core/Src/ndef.c` *(new)* | Hardware-independent parser that takes raw NDEF bytes and extracts a null-terminated `user_id` string + length/character validation. |
| **4. Reader State Machine & ISR** | `Core/Inc/nfc_reader.h`, `Core/Src/nfc_reader.c` *(new)*<br>`Core/Src/stm32f3xx_it.c`, `Core/Src/main.c` | `EXTI9_5_IRQHandler` sets a flag on `PA8` falling edge; `NFC_Reader_Poll()` in `main()` waits for RF release, reads NDEF, parses `user_id`, handles errors/retries, and always closes the I2C session. |

---

## 3. Step-by-Step Implementation Roadmap

Each milestone has a concrete **hardware test gate** — verify it before moving to the next step.

### Milestone 0 — Prerequisites (Wiring, 1 ms Tick, Debug Print)
**Files:** `Core/Src/tim.c`, `Core/Inc/tim.h`, `Core/Src/stm32f3xx_it.c`, `Core/Src/usart.c`, `Core/Inc/usart.h`, `Core/Src/main.c`

1. **Hardware check** (per [`hardware_config.md`](hardware_config.md)):
   - Wire `3V3`, `GND`, `PB6` (SCL), `PB7` (SDA), `PA8` (GPO), `PA7` (`RF_DISABLE`, already driven LOW in `MX_GPIO_Init`).
   - Verify **4.7 kΩ pull-ups** to 3.3 V exist on both `SDA` and `SCL` (check MB1161-A board; add on breadboard if missing).
   - Keep `PA5` and `PA6` floating (shorted to `PB7`/`PB6` via SB16/SB18 on Nucleo-32).
2. **Enable TIM6 1 ms tick:**
   - `MX_TIM6_Init()` configures Prescaler=63, ARR=999 (1 ms) and NVIC, **but CubeMX LL does not start the timer or enable update IRQ automatically**.
   - In `tim.c` (`USER CODE` block): add `TIM6_Start()` calling `LL_TIM_EnableIT_UPDATE(TIM6)` + `LL_TIM_EnableCounter(TIM6)`, and `uint32_t TIM6_GetTick(void)`.
   - In `stm32f3xx_it.c` (`TIM6_DAC1_IRQHandler`): check `LL_TIM_IsActiveFlag_UPDATE(TIM6)`, clear it, and increment `volatile uint32_t g_ms_ticks`.
3. **Minimal UART2 TX helper:**
   - In `usart.c` (`USER CODE` block): implement `USART2_SendBytes()` / `USART2_Print()` polling `LL_USART_IsActiveFlag_TXE(USART2)` + `LL_USART_TransmitData8()`.

- **Test gate:** Flash MCU, open serial terminal at `115200 8N1`, confirm periodic tick/heartbeat log prints every 1 s.

> **29.11.2026: Status: implemented.** Boot log prints banner + I2C pull-up self-test (PB6/PB7 briefly switched to input with internal pull-down; external pull-up ⇒ reads High). Heartbeat every 1 s toggles LD3 (PB3) and prints `GPO(PA8)` level, GPO falling-edge counter (EXTI8) and `RF_DIS(PA7)`.
>
> Verify: `picocom -b 115200 /dev/ttyACM0` (exit: `Ctrl+A`, `Ctrl+X`). Expected:
> ```text
> === vrs_team_project: NFC locker ===
> SYSCLK: 64000000 Hz
> I2C pull-up SCL(PB6): OK
> I2C pull-up SDA(PB7): OK
> I2C1 bus: idle
> [1000 ms] alive | GPO(PA8)=1 edges=0 | RF_DIS(PA7)=0
> ```
> Tap the phone (NFC Tools → Read) on the antenna: `edges` should increase (default M24SR GPO config signals RF session), proving the GPO→PA8 wire.

---

### Milestone 1 — Low-Level I2C1 LL Transport (`i2c.h` / `i2c.c`)
**Files:** `Core/Inc/i2c.h`, `Core/Src/i2c.c` *(inside `USER CODE` blocks)*

Key STM32F3 LL detail:
- `LL_I2C_HandleTransfer()` expects the **8-bit left-shifted address** (`0xAC = 0x56 << 1`), **not** `0x56`.
- `MX_I2C1_Init()` already configures `PB6`/`PB7` open-drain AF4, 100 kHz timing (`0x00201D2B` from HSI), analog filter ON, clock stretching ON.

Implement in `i2c.h` / `i2c.c`:

```c
typedef enum {
    I2C_OK = 0,
    I2C_ERR_NACK,
    I2C_ERR_TIMEOUT,
    I2C_ERR_BUS
} i2c_status_t;

i2c_status_t I2C1_Write(uint8_t addr8, const uint8_t *data, uint16_t len, uint32_t timeout_ms);
i2c_status_t I2C1_Read(uint8_t addr8, uint8_t *data, uint16_t len, uint32_t timeout_ms);
i2c_status_t I2C1_Probe(uint8_t addr8, uint32_t timeout_ms);
void         I2C1_ResetBus(void);
```

Implementation notes:
- Wait until `!LL_I2C_IsActiveFlag_BUSY(I2C1)` with timeout.
- Clear stale flags (`STOPF`, `NACKF`, `BERR`, `ARLO`) before starting a transfer.
- **Write (`len <= 255`):**
  1. `LL_I2C_HandleTransfer(I2C1, addr8, LL_I2C_ADDRSLAVE_7BIT, len, LL_I2C_MODE_AUTOEND, LL_I2C_GENERATE_START_WRITE);`
  2. Loop `len` bytes: wait for `TXIS` (abort if `NACKF` / `BERR` / `ARLO` / timeout) → `LL_I2C_TransmitData8(I2C1, data[i])`.
  3. Wait for `STOPF` (with timeout), then `LL_I2C_ClearFlag_STOP(I2C1)`.
  4. If `NACKF` fired, clear `NACKF` and `STOPF`, return `I2C_ERR_NACK` (**do not treat NACK as a fatal bus error** — M24SR uses NACK while busy or during RF sessions!).
- **Read (`len <= 255`):**
  1. `LL_I2C_HandleTransfer(I2C1, addr8, LL_I2C_ADDRSLAVE_7BIT, len, LL_I2C_MODE_AUTOEND, LL_I2C_GENERATE_START_READ);`
  2. Loop `len` bytes: wait for `RXNE` (abort if `NACKF` / `BERR` / `ARLO` / timeout) → `data[i] = LL_I2C_ReceiveData8(I2C1)`.
  3. Wait for `STOPF`, clear `STOPF`.
- Keep single transfers `<= 255` bytes (M24SR max APDU payload is ~246 bytes anyway, so `RELOAD` mode is not needed).
- **`I2C1_ResetBus()`:** software reset (`LL_I2C_Disable(I2C1)` → short delay → `LL_I2C_Enable(I2C1)`) if `BUSY` sticks after a glitch.

- **Test gate:** Send 1-byte `0x26` (`GetI2CSession`) to `0xAC` and verify `I2C_OK` (ACK). Immediately send 3-byte `0xC2, 0xE0, 0xB4` (`Deselect`) and verify `I2C_OK`. Tap the tag with NFC Tools to confirm the phone can still read/write it.

---

### Milestone 2 — M24SR Protocol & Framing Layer (`m24sr.h` / `m24sr.c`)
**Files:** `Core/Inc/m24sr.h`, `Core/Src/m24sr.c` *(new)*

Unlike plain I2C EEPROMs, **M24SR does not use simple register addresses**. Every operation is an **ISO/IEC 7816-4 APDU** wrapped in an **ISO/IEC 14443-4 I-Block**:

```text
TX Frame: [ PCB (1 B) ] [ C-APDU (4..N B) ] [ CRC_L (1 B) ] [ CRC_H (1 B) ]
RX Frame: [ PCB (1 B) ] [ R-APDU data (0..M B) ] [ SW1 (1 B) ] [ SW2 (1 B) ] [ CRC_L ] [ CRC_H ]
```

What to implement in `m24sr.c`:
1. **CRC-16 (ISO 14443-B / CRC_B):**
   - Init value: `0x6363`, reflected polynomial: `0x8408` (LSB-first), **no final inversion**.
   - Appended little-endian: `[crc & 0xFF, (crc >> 8) & 0xFF]`.
   - Sanity check: `CRC16({0xC2})` must equal `0xB4E0` → bytes `0xE0, 0xB4` (matching `Deselect = {0xC2, 0xE0, 0xB4}`)!
2. **Session Management:**
   - `M24SR_GetI2CSession()`: `I2C1_Write(0xAC, {0x26}, 1)` — fails with `NACK` if RF session is active. Reset internal `block_num = 0` when session opens!
   - `M24SR_KillRFSession()`: `I2C1_Write(0xAC, {0x52}, 1)` — emergency/init fallback only; avoid during normal phone writes so you don't corrupt an in-progress write.
   - `M24SR_Deselect()`: `I2C1_Write(0xAC, {0xC2, 0xE0, 0xB4}, 3)`, poll read 3 bytes (`0xC2, 0xE0, 0xB4`). **Must be called at the end of every I2C session (even on errors).**
3. **I-Block Exchange (`M24SR_Transceive`):**
   - Build TX buffer: `PCB = 0x02 | (block_num & 0x01)`, copy C-APDU, append 2-byte CRC-16. Toggle `block_num ^= 1` after each successful exchange.
   - Write frame via `I2C1_Write(0xAC, tx, tx_len, ...)`.
   - **Poll for response:** M24SR takes ~1–15 ms to execute a command and NACKs reads until ready. Retry `I2C1_Read(0xAC, rx, rx_len, ...)` every 1–2 ms up to timeout (~200 ms) until `I2C_OK`.
   - **Handle `S(WTX)` (Waiting Time Extension):** if `rx[0] == 0xF2`, M24SR needs more time — echo the 4-byte WTX frame back (`{0xF2, rx[1], crc_l, crc_h}`) and resume polling the real response.
   - Verify RX CRC-16 and check status bytes `SW1 == 0x90 && SW2 == 0x00`.
4. **Core APDU Commands:**
   - `M24SR_SelectApplication()`: C-APDU `00 A4 04 00 07 D2 76 00 00 85 01 01 00` (13 B), expect 5 B response (`PCB 90 00 CRC_L CRC_H`).
   - `M24SR_SelectFile(uint16_t file_id)`: C-APDU `00 A4 00 0C 02 <HI> <LO>` (7 B), expect 5 B response.
     - `0xE101` = System File
     - `0xE103` = Capability Container (CC) File
     - `0x0001` = NDEF File
   - `M24SR_ReadBinary(uint16_t offset, uint8_t *out, uint8_t len)`: C-APDU `00 B0 <OFF_HI> <OFF_LO> <LEN>` (5 B), expect `len + 5` B response (`PCB <data...> 90 00 CRC_L CRC_H`).
   - `M24SR_Verify(uint16_t pwd_id, const uint8_t pwd[16])`: C-APDU `00 20 <ID_HI> <ID_LO> 10 <16 B>` (21 B). For I2C password: `pwd_id = 0x0003`, default password = 16 bytes of `0x00`.
   - `M24SR_UpdateBinary(uint16_t offset, const uint8_t *data, uint8_t len)`: C-APDU `00 D6 <OFF_HI> <OFF_LO> <LEN> <data...>`.

- **Test gate:** Run `GetI2CSession` → `SelectApplication` → `Deselect`. Confirm `SW1 SW2 = 0x90 0x00` and valid CRC printed over UART.

---

### Milestone 3 — Read System File & Raw NDEF File (`m24sr.c`)
**Files:** `Core/Inc/m24sr.h`, `Core/Src/m24sr.c`

1. **System File read (`M24SR_ReadSystemFile`):**
   - `SelectApplication` → `SelectFile(0xE101)` → `ReadBinary(0x0000, buf, 18)`.
   - Useful fields to log during bring-up:
     - Offset `0x0004`: **GPO configuration byte** (1 B)
     - Offset `0x0008..0x000E`: **7-byte M24SR chip UID** (great proof that CRC + `ReadBinary` work!)
2. **NDEF File read (`M24SR_ReadNdefRaw`):**
   - `SelectApplication` → `SelectFile(0x0001)`.
   - `ReadBinary(0x0000, len_buf, 2)` → `uint16_t nlen = ((uint16_t)len_buf[0] << 8) | len_buf[1];` (big-endian!).
   - If `nlen == 0`, return empty (no message). Clamp or reject if `nlen > max_buf_len`.
   - Read `nlen` bytes starting at offset `0x0002` (in chunks of e.g. `<= 200` bytes per `ReadBinary`).
   - Always call `M24SR_Deselect()` before returning.

- **Test gate:** Write `"TEST_123"` as a Text record using **NFC Tools**, reset STM32, and dump `NLEN` + hex bytes of the NDEF file over UART. Verify you see `0xD1 0x01 ... 0x54 0x02 'e' 'n' 'T' 'E' 'S' 'T' '_' '1' '2' '3'`.

---

### Milestone 4 — NDEF Text Record Parser (`ndef.h` / `ndef.c`)
**Files:** `Core/Inc/ndef.h`, `Core/Src/ndef.c` *(new)*

Binary layout of a typical single NDEF Text record written by NFC Tools:

```text
Byte 0: Header (e.g. 0xD1 = MB=1, ME=1, CF=0, SR=1, IL=0, TNF=0x01 Well-Known)
Byte 1: TYPE_LENGTH (0x01)
Byte 2: PAYLOAD_LENGTH (1 B if SR=1, or 4 B big-endian if SR=0)
[Optional ID_LENGTH if IL=1]
Next:   TYPE = 'T' (0x54)
[Optional ID bytes]
Payload[0]: Status byte
            - bit 7: 0 = UTF-8, 1 = UTF-16
            - bits 5..0: lang_len (e.g. 2 for "en")
Payload[1 .. lang_len]: Language code (e.g. "en")
Payload[1 + lang_len .. end]: UTF-8 text string (our User ID!)
```

Implement:
```c
typedef enum {
    NDEF_OK = 0,
    NDEF_ERR_EMPTY,
    NDEF_ERR_INVALID_FORMAT,
    NDEF_ERR_NOT_TEXT,
    NDEF_ERR_UNSUPPORTED_ENCODING,
    NDEF_ERR_BUFFER_TOO_SMALL
} ndef_status_t;

ndef_status_t NDEF_ParseText(const uint8_t *raw, uint16_t raw_len,
                             char *out_text, uint16_t out_size);
```

- Check bounds at every step (never trust raw EEPROM lengths).
- Support both `SR=1` (short record, < 256 B) and `IL=1` (skip optional ID field).
- Reject UTF-16 (`status & 0x80`) or non-`'T'` records cleanly.
- Null-terminate `out_text` and validate characters (printable ASCII, strip trailing `\r`/`\n` if any).

- **Test gate:** Write different IDs (`USR_001`, `CUR_42`) from NFC Tools → STM32 prints `USER_ID=USR_001` cleanly over UART.

---

### Milestone 5 — GPO Interrupt-Driven Automatic Read (`m24sr.c`, `stm32f3xx_it.c`, `nfc_reader.h/c`)
**Files:** `Core/Inc/nfc_reader.h`, `Core/Src/nfc_reader.c` *(new)*, `Core/Src/stm32f3xx_it.c`, `Core/Src/main.c`

1. **Configure M24SR GPO pin at startup (`M24SR_ConfigureGPO`):**
   - GPO config byte in System File (`0xE101`, offset `0x0004`):
     - Upper nibble (`0xF0`) = **RF GPO mode**: set to `0x30` (**MIP** — GPO pulls LOW when RF writes a non-empty NDEF message).
     - Lower nibble (`0x0F`) = **I2C GPO mode**: set to `0x00` (**High-Z / disabled**) so our own I2C reads do **not** trigger false EXTI8 interrupts!
     - Target GPO byte = **`0x30`** (`(0x3 << 4) | 0x0`).
   - Sequence (only write if current GPO byte `!= 0x30` to save EEPROM write cycles):
     `GetI2CSession` → `SelectApplication` → `SelectFile(0xE101)` → `ReadBinary(0x0004, 1)` → if `!= 0x30`: `Verify(0x0003, zeros_16)` → `UpdateBinary(0x0004, {0x30}, 1)` → `Deselect`.
   - Clear any pending `LL_EXTI_LINE_8` flag after init.
2. **EXTI8 ISR (`Core/Src/stm32f3xx_it.c`):**
   - Inside `EXTI9_5_IRQHandler()` (`/* USER CODE BEGIN LL_EXTI_LINE_8 */`):
     ```c
     NFC_Reader_OnGpoIrq(); // ONLY sets volatile uint8_t g_gpo_triggered = 1;
     ```
   - Never perform I2C transfers or delays inside the ISR!
3. **Non-blocking Reader State Machine (`nfc_reader.c`, called from `while (1)` in `main.c`):**
   - `NFC_STATE_IDLE`: waits for `g_gpo_triggered`. When set, clears flag, records timestamp, transitions to `NFC_STATE_WAIT_RF_END`.
   - `NFC_STATE_WAIT_RF_END`: every ~20 ms, tries `M24SR_GetI2CSession()` (`0x26`).
     - While the phone is still held close, M24SR NACKs `0x26` — keep waiting (do **not** use `KillRFSession` here!).
     - Once `0x26` ACKs, the RF session is finished → transition to `NFC_STATE_READ_NDEF`.
     - If timeout (~2–3 s) expires, return to `NFC_STATE_IDLE` and log timeout.
   - `NFC_STATE_READ_NDEF`:
     - Read NDEF file (`SelectApplication` → `SelectFile(0x0001)` → `ReadBinary`), then **always `M24SR_Deselect()`**.
     - Parse via `NDEF_ParseText()`.
     - Optional anti-replay: either clear NDEF length (`UpdateBinary(0x0000, {0x00, 0x00}, 2)` before `Deselect`) **or** add a cooldown (e.g. 1.5 s) so duplicate GPO edges from one tap do not fire twice.
     - Emit `user_id` event callback (for now: print `ID:<user_id>\r\n` on `USART2`).
     - Return to `NFC_STATE_IDLE`.

- **Test gate:** Power on MCU once. Tap phone with NFC Tools → Write `"USR_001"` → remove phone → MCU automatically prints `ID:USR_001` without reset. Immediately tap again with `"USR_002"` → MCU prints `ID:USR_002`.

---

### Milestone 6 — Handoff to Next Tasks (UART PC Protocol & Locker Control)
Once Milestone 5 is rock-solid, `nfc_reader` provides a clean boundary for the rest of Heorhii's tasks in `README.md`:
- Replace the debug UART print with the structured PC protocol frame (e.g. `NFC:<user_id>\n`).
- Add `USART2` RX ring buffer (in `USART2_IRQHandler`) to receive unlock commands from the C++ PC client (`OPEN:1`, `OPEN:2`) and drive `TIM3` PWM (`PB4`/`PB5`) for the SG90 servos.

---

## 4. Common M24SR Pitfalls to Watch Out For

1. **Forgetting `M24SR_Deselect()` (`0xC2 0xE0 0xB4`):** Leaves the I2C session open indefinitely — the smartphone will fail to detect or write the tag until power-cycle. Always deselect on **every** exit path (including errors).
2. **Wrong I2C address shift in LL:** `0x56` is the 7-bit address; STM32 LL `LL_I2C_HandleTransfer()` takes `0xAC` (`0x56 << 1`).
3. **Treating NACK as a hard fault:** M24SR intentionally NACKs during RF sessions and while processing commands internally. Always retry on `I2C_ERR_NACK` with a bounded timeout.
4. **Calling I2C inside `EXTI9_5_IRQHandler`:** Blocks interrupts and breaks TIM6/SysTick timeouts. Only set a `volatile` flag in the ISR.
5. **Forgetting to disable I2C GPO nibble:** Leaving the lower nibble of System File offset `0x0004` non-zero makes M24SR pull `PA8` low during your own I2C reads, creating an endless self-trigger loop. Keep it `0x00` (`GPO = 0x30`).
6. **Modifying outside `USER CODE` blocks:** In CubeMX-managed files (`i2c.c`, `tim.c`, `usart.c`, `stm32f3xx_it.c`, `main.c`), keep all custom code inside `/* USER CODE BEGIN ... */` / `/* USER CODE END ... */` so `.ioc` changes never wipe your work.
