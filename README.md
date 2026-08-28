# S32K146

## LIN slave — drop in LinIf and run

**HW:** LPUART2, PTD6=RX, PTD7=TX (EVB TJA1027)  
**Switch:** `#define EN_LIN_SLAVE` in `user_config.h` (already enabled)

### Already wired
| Step | Where |
|------|--------|
| Clock / pins / 1ms timer | `main.c` `BSP_init` |
| `LIN_Slave_Init` + `LinIf_Init` | `LIN_BSP_Init()` in `BSP_init` |
| 1ms `LIN_Slave_MainFunction` + `LinIf_MainFunction` | `BOOTLOADER_MAIN_Demo` |

### You only edit
`Sources/S32K146_CAN_OTA/HAL/lin_slave_hal/src/LinIf_User.c`  
(or replace those symbols with your real LinIf `.c`)

### S32DS: add to project
- Include: `.../lin_slave_hal/inc`
- Sources: `lin_slave_hal.c`, `lin_slave_bsp.c`, `LinIf_User.c`
