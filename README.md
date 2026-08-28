# S32K146

LIN slave low-level driver (no LINIF, no CANFD) lives under:

`Sources/S32K146_CAN_OTA/HAL/lin_slave_hal/`

- Hardware: LPUART1 (`PTC6` RX / `PTC7` TX), LIN break detect
- API: `lin_slave_hal.h` — feed your own LINIF via header/rx/tx/error callbacks
- Example glue: `lin_slave_example.c`
