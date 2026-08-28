# S32K146

LIN slave low-level driver (no LINIF, no CANFD):

`Sources/S32K146_CAN_OTA/HAL/lin_slave_hal/`

- Hardware: **LPUART2** on **PTD6 (RX) / PTD7 (TX)** — S32K146EVB official LIN (TJA1027)
- Not OpenSDA: PTC6/PTC7 is LPUART1 debug UART
- API: `lin_slave_hal.h` — callbacks for your LINIF
- Example: `lin_slave_example.c`
