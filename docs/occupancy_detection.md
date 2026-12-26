# Locker occupancy detection

Both VL53L1-SATEL boards share I2C1 (PB6 SCL, PB7 SDA). Each has its own
shutdown input. See [wiring notes](hardware_config.md#wiring-notes).

| Cell | XSDN | Assigned 7-bit address |
|---|---|---|
| 1 | PA0 | 0x30 |
| 2 | PA1 | 0x31 |

## Decision rules

Each sensor runs in short mode with a 50 ms timing budget and a nominal
100 ms interval. The main loop polls every 10 ms. Only a fresh valid range
updates that cell's five-sample median. During startup the filter uses
the available samples, averaging the middle pair for even counts.

| Filtered distance | Effect |
|---|---|
| Below 150 mm | Three consecutive readings confirm LOADED |
| 150–180 mm inclusive | Keep the current state and cancel any pending change |
| Above 180 mm | Three consecutive readings confirm FREE |

Each cell starts UNKNOWN. A change of candidate starts a new count at one.
Invalid ranges and I2C errors cancel pending confirmation. A normal poll with
no new data leaves the count alone. After 300 ms without a valid sample,
the state becomes UNKNOWN and the next sample starts a fresh median window.
Recovery requires three qualifying readings. At 10 Hz confirmation adds
about 200 ms after the first qualifying filtered reading.

Read the last confirmed state with `Occupancy_GetState(1)` or
`Occupancy_GetState(2)`. Never treat UNKNOWN as an available locker.

## Inspect and calibrate

Set `VL53L1_PLOT_CELL` in `Core/Inc/vl53l1.h`, rebuild and flash.
Use USART2 at 115200 baud, 8N1.

- **0** prints diagnostics for both cells, including lines like
  `Cell 1: 120 mm, median 122 mm, state=LOADED`.
- **1** (default) or **2** streams only that cell's raw and median distances
  in millimetres. Use SerialPlot with two comma-separated ASCII channels.
  Occupancy processing continues for both cells.

The thresholds are provisional. With sensors mounted, record the median
range in each empty cell and with representative items at several positions.
Choose each cell's limits in `Core/Src/occupancy.c` so the largest loaded
distance is below the lower limit and the smallest empty distance is above
the upper limit. If these ranges overlap, adjust sensor placement and retest.
Verify insertion and removal independently in both cells.
