/*
 * LIN Slave LLD implementation — S32K146 LPUART2 (EVB LIN / TJA1027).
 *
 * State machine:
 *   WAIT_BREAK -> WAIT_SYNC -> WAIT_PID -> RX_DATA / TX_DATA -> WAIT_BREAK
 *
 * Uses LPUART registers directly (no LPUART_DRV) so LIN break IRQ is owned here.
 */

#include "lin_slave_hal.h"
#include "device_registers.h"
#include "clock_manager.h"
#include "interrupt_manager.h"
#include "status.h"

/*******************************************************************************
 * Private types / macros
 ******************************************************************************/

typedef enum
{
    LIN_ST_UNINIT = 0,
    LIN_ST_WAIT_BREAK,
    LIN_ST_WAIT_SYNC,
    LIN_ST_WAIT_PID,
    LIN_ST_RX_DATA,
    LIN_ST_TX_DATA
} lin_slave_state_t;

#define LIN_SYNC_BYTE           (0x55U)
#define LIN_PID_DIAG_MASTERREQ  (0x3CU)
#define LIN_PID_DIAG_SLAVERESP  (0x3DU)

#define LIN_STAT_ERR_FLAGS      (LPUART_STAT_OR_MASK | LPUART_STAT_NF_MASK | \
                                 LPUART_STAT_FE_MASK | LPUART_STAT_PF_MASK)

/*******************************************************************************
 * Private data
 ******************************************************************************/

static LPUART_Type * const s_linBase = LIN_SLAVE_LPUART_BASE;
static volatile lin_slave_state_t s_state = LIN_ST_UNINIT;
static lin_slave_callbacks_t s_cb;
static uint32_t s_baudRate = LIN_SLAVE_DEFAULT_BAUD;

static uint8_t s_pid;
static uint8_t s_frameLen;
static uint8_t *s_frameData;
static lin_slave_checksum_t s_csType;
static uint8_t s_byteIndex;
static uint8_t s_checksum;
static uint8_t s_rxLocalBuf[LIN_SLAVE_MAX_DATA_LEN];
static volatile uint16_t s_timeoutMs;
static volatile bool s_timeoutArmed;

/*******************************************************************************
 * Register helpers
 ******************************************************************************/

static void LIN_Hw_WriteTe(LPUART_Type *base, bool enable)
{
    uint32_t ctrl = base->CTRL;
    if (enable)
    {
        ctrl |= LPUART_CTRL_TE_MASK;
    }
    else
    {
        ctrl &= ~LPUART_CTRL_TE_MASK;
    }
    base->CTRL = ctrl;
    while (((base->CTRL & LPUART_CTRL_TE_MASK) != 0U) != enable)
    {
    }
}

static void LIN_Hw_WriteRe(LPUART_Type *base, bool enable)
{
    uint32_t ctrl = base->CTRL;
    if (enable)
    {
        ctrl |= LPUART_CTRL_RE_MASK;
    }
    else
    {
        ctrl &= ~LPUART_CTRL_RE_MASK;
    }
    base->CTRL = ctrl;
    while (((base->CTRL & LPUART_CTRL_RE_MASK) != 0U) != enable)
    {
    }
}

static void LIN_Hw_ClearErrors(LPUART_Type *base)
{
    base->STAT = (base->STAT & ~(LPUART_STAT_LBKDIF_MASK)) | LIN_STAT_ERR_FLAGS;
}

static void LIN_Hw_ClearBreakFlag(LPUART_Type *base)
{
    base->STAT = (base->STAT & ~(LIN_STAT_ERR_FLAGS)) | LPUART_STAT_LBKDIF_MASK;
}

static void LIN_Hw_FlushRx(LPUART_Type *base)
{
    while ((base->STAT & LPUART_STAT_RDRF_MASK) != 0U)
    {
        (void)base->DATA;
    }
}

static uint8_t LIN_Hw_ReadData(LPUART_Type *base)
{
    return (uint8_t)(base->DATA & 0xFFU);
}

static void LIN_Hw_WriteData(LPUART_Type *base, uint8_t data)
{
    base->DATA = data;
}

static void LIN_Hw_EnableLbkdie(LPUART_Type *base, bool enable)
{
    if (enable)
    {
        base->BAUD |= LPUART_BAUD_LBKDIE_MASK;
    }
    else
    {
        base->BAUD &= ~LPUART_BAUD_LBKDIE_MASK;
    }
}

static void LIN_Hw_EnableRie(LPUART_Type *base, bool enable)
{
    if (enable)
    {
        base->CTRL |= LPUART_CTRL_RIE_MASK;
    }
    else
    {
        base->CTRL &= ~LPUART_CTRL_RIE_MASK;
    }
}

static void LIN_Hw_EnableTie(LPUART_Type *base, bool enable)
{
    if (enable)
    {
        base->CTRL |= LPUART_CTRL_TIE_MASK;
    }
    else
    {
        base->CTRL &= ~LPUART_CTRL_TIE_MASK;
    }
}

static void LIN_Hw_EnableTcie(LPUART_Type *base, bool enable)
{
    if (enable)
    {
        base->CTRL |= LPUART_CTRL_TCIE_MASK;
    }
    else
    {
        base->CTRL &= ~LPUART_CTRL_TCIE_MASK;
    }
}

static void LIN_Hw_EnableErrorIrq(LPUART_Type *base, bool enable)
{
    uint32_t mask = LPUART_CTRL_ORIE_MASK | LPUART_CTRL_NEIE_MASK |
                    LPUART_CTRL_FEIE_MASK | LPUART_CTRL_PEIE_MASK;
    if (enable)
    {
        base->CTRL |= mask;
    }
    else
    {
        base->CTRL &= ~mask;
    }
}

/*******************************************************************************
 * Private helpers
 ******************************************************************************/

static void LIN_Slave_ReportError(lin_slave_error_t err)
{
    uint8_t pid = s_pid;

    if (s_cb.errorIndication != NULL)
    {
        s_cb.errorIndication(pid, err);
    }
}

static void LIN_Slave_GotoWaitBreak(void)
{
    LPUART_Type *base = s_linBase;

    s_state = LIN_ST_WAIT_BREAK;
    s_byteIndex = 0U;
    s_frameLen = 0U;
    s_frameData = NULL;
    s_timeoutArmed = false;
    s_timeoutMs = 0U;

    LIN_Hw_FlushRx(base);
    LIN_Hw_ClearBreakFlag(base);
    LIN_Hw_ClearErrors(base);

    LIN_Hw_EnableLbkdie(base, true);
    LIN_Hw_EnableRie(base, false);
    LIN_Hw_EnableTie(base, false);
    LIN_Hw_EnableTcie(base, false);
}

static bool LIN_Slave_ConfigBaud(uint32_t desiredBaud)
{
    uint16_t sbr;
    uint16_t sbrTemp;
    uint16_t i;
    uint32_t osr;
    uint32_t tempDiff;
    uint32_t calculatedBaud;
    uint32_t baudDiff;
    uint32_t srcClk = 0U;
    uint32_t baudReg;
    LPUART_Type *base = s_linBase;

    if (desiredBaud == 0U)
    {
        return false;
    }

    if (STATUS_SUCCESS != CLOCK_SYS_GetFreq(LIN_SLAVE_LPUART_CLK_NAME, &srcClk))
    {
        return false;
    }
    if (srcClk < (desiredBaud * 4U))
    {
        return false;
    }

    osr = 4U;
    sbr = (uint16_t)(srcClk / (desiredBaud * osr));
    if (sbr == 0U)
    {
        sbr = 1U;
    }
    calculatedBaud = srcClk / (osr * sbr);
    baudDiff = (calculatedBaud > desiredBaud) ? (calculatedBaud - desiredBaud)
                                              : (desiredBaud - calculatedBaud);

    for (i = 5U; i <= 32U; i++)
    {
        sbrTemp = (uint16_t)(srcClk / (desiredBaud * i));
        if (sbrTemp == 0U)
        {
            continue;
        }
        calculatedBaud = srcClk / ((uint32_t)i * sbrTemp);
        tempDiff = (calculatedBaud > desiredBaud) ? (calculatedBaud - desiredBaud)
                                                  : (desiredBaud - calculatedBaud);
        if (tempDiff <= baudDiff)
        {
            baudDiff = tempDiff;
            osr = i;
            sbr = sbrTemp;
        }
    }

    baudReg = base->BAUD;
    baudReg &= ~(LPUART_BAUD_SBR_MASK | LPUART_BAUD_OSR_MASK | LPUART_BAUD_BOTHEDGE_MASK);
    baudReg |= (sbr & LPUART_BAUD_SBR_MASK);
    baudReg |= LPUART_BAUD_OSR(osr - 1U);
    if ((osr > 3U) && (osr < 8U))
    {
        baudReg |= LPUART_BAUD_BOTHEDGE_MASK;
    }
    base->BAUD = baudReg;

    s_baudRate = desiredBaud;
    (void)s_baudRate;
    return true;
}

static void LIN_Slave_ArmTimeout(void)
{
    s_timeoutMs = (uint16_t)LIN_SLAVE_FRAME_TIMEOUT_MS;
    s_timeoutArmed = true;
}

static void LIN_Slave_StartRxResponse(void)
{
    s_byteIndex = 0U;
    s_state = LIN_ST_RX_DATA;
    LIN_Slave_ArmTimeout();
    LIN_Hw_EnableRie(s_linBase, true);
}

static void LIN_Slave_StartTxResponse(void)
{
    LPUART_Type *base = s_linBase;

    s_byteIndex = 0U;
    s_checksum = LIN_Slave_CalcChecksum(s_pid, s_frameData, s_frameLen, s_csType);
    s_state = LIN_ST_TX_DATA;
    LIN_Slave_ArmTimeout();

    LIN_Hw_EnableRie(base, false);
    LIN_Hw_EnableTie(base, true);
}

static void LIN_Slave_HandlePid(uint8_t pid)
{
    lin_slave_response_t resp = LIN_SLAVE_RESPONSE_IGNORE;
    uint8_t length = 0U;
    uint8_t *data = NULL;
    lin_slave_checksum_t cs = LIN_SLAVE_CHECKSUM_ENHANCED;

    s_pid = pid;

    if (!LIN_Slave_CheckPidParity(pid))
    {
        LIN_Slave_ReportError(LIN_SLAVE_ERR_PID_PARITY);
        LIN_Slave_GotoWaitBreak();
        return;
    }

    if ((LIN_Slave_GetFrameId(pid) == LIN_PID_DIAG_MASTERREQ) ||
        (LIN_Slave_GetFrameId(pid) == LIN_PID_DIAG_SLAVERESP))
    {
        cs = LIN_SLAVE_CHECKSUM_CLASSIC;
    }

    if (s_cb.headerIndication != NULL)
    {
        s_cb.headerIndication(pid, &resp, &length, &data, &cs);
    }

    s_csType = cs;

    if ((resp == LIN_SLAVE_RESPONSE_IGNORE) || (length == 0U) || (length > LIN_SLAVE_MAX_DATA_LEN))
    {
        LIN_Slave_GotoWaitBreak();
        return;
    }

    s_frameLen = length;

    if (resp == LIN_SLAVE_RESPONSE_RX)
    {
        s_frameData = (data != NULL) ? data : s_rxLocalBuf;
        LIN_Slave_StartRxResponse();
    }
    else if (resp == LIN_SLAVE_RESPONSE_TX)
    {
        if (data == NULL)
        {
            LIN_Slave_ReportError(LIN_SLAVE_ERR_BUSY);
            LIN_Slave_GotoWaitBreak();
            return;
        }
        s_frameData = data;
        LIN_Slave_StartTxResponse();
    }
    else
    {
        LIN_Slave_GotoWaitBreak();
    }
}

static void LIN_Slave_HandleRxByte(uint8_t byte)
{
    if (s_byteIndex < s_frameLen)
    {
        s_frameData[s_byteIndex] = byte;
        s_byteIndex++;
        return;
    }

    {
        uint8_t expected = LIN_Slave_CalcChecksum(s_pid, s_frameData, s_frameLen, s_csType);
        if (byte != expected)
        {
            LIN_Slave_ReportError(LIN_SLAVE_ERR_CHECKSUM);
            LIN_Slave_GotoWaitBreak();
            return;
        }
    }

    if (s_cb.rxIndication != NULL)
    {
        s_cb.rxIndication(s_pid, s_frameData, s_frameLen);
    }
    LIN_Slave_GotoWaitBreak();
}

static void LIN_Slave_HandleTxEmpty(void)
{
    LPUART_Type *base = s_linBase;

    if (s_byteIndex < s_frameLen)
    {
        LIN_Hw_WriteData(base, s_frameData[s_byteIndex]);
        s_byteIndex++;
        return;
    }

    if (s_byteIndex == s_frameLen)
    {
        LIN_Hw_WriteData(base, s_checksum);
        s_byteIndex++;
        LIN_Hw_EnableTie(base, false);
        LIN_Hw_EnableTcie(base, true);
    }
}

static void LIN_Slave_HandleTxComplete(void)
{
    LIN_Hw_EnableTcie(s_linBase, false);

    if (s_cb.txConfirmation != NULL)
    {
        s_cb.txConfirmation(s_pid);
    }
    LIN_Slave_GotoWaitBreak();
}

static void LIN_Slave_IRQHandler(void)
{
    LPUART_Type *base = s_linBase;
    uint32_t stat = base->STAT;

    if ((stat & LIN_STAT_ERR_FLAGS) != 0U)
    {
        if (((stat & LPUART_STAT_RDRF_MASK) != 0U) || ((stat & LPUART_STAT_OR_MASK) != 0U))
        {
            (void)LIN_Hw_ReadData(base);
        }
        LIN_Hw_ClearErrors(base);

        if (s_state != LIN_ST_WAIT_BREAK)
        {
            LIN_Slave_ReportError(LIN_SLAVE_ERR_FRAMING);
        }
        LIN_Slave_GotoWaitBreak();
        return;
    }

    if ((stat & LPUART_STAT_LBKDIF_MASK) != 0U)
    {
        LIN_Hw_ClearBreakFlag(base);

        s_state = LIN_ST_WAIT_SYNC;
        s_pid = 0U;
        LIN_Slave_ArmTimeout();

        LIN_Hw_EnableLbkdie(base, true);
        LIN_Hw_EnableRie(base, true);
        LIN_Hw_EnableTie(base, false);
        LIN_Hw_EnableTcie(base, false);
    }

    if ((s_state == LIN_ST_TX_DATA) &&
        ((base->STAT & LPUART_STAT_TDRE_MASK) != 0U) &&
        ((base->CTRL & LPUART_CTRL_TIE_MASK) != 0U))
    {
        LIN_Slave_HandleTxEmpty();
    }

    if ((s_state == LIN_ST_TX_DATA) &&
        ((base->STAT & LPUART_STAT_TC_MASK) != 0U) &&
        ((base->CTRL & LPUART_CTRL_TCIE_MASK) != 0U))
    {
        LIN_Slave_HandleTxComplete();
    }

    if ((base->STAT & LPUART_STAT_RDRF_MASK) != 0U)
    {
        uint8_t byte = LIN_Hw_ReadData(base);

        switch (s_state)
        {
            case LIN_ST_WAIT_SYNC:
                if (byte == LIN_SYNC_BYTE)
                {
                    s_state = LIN_ST_WAIT_PID;
                    LIN_Slave_ArmTimeout();
                }
                else
                {
                    LIN_Slave_ReportError(LIN_SLAVE_ERR_SYNC);
                    LIN_Slave_GotoWaitBreak();
                }
                break;

            case LIN_ST_WAIT_PID:
                LIN_Slave_HandlePid(byte);
                break;

            case LIN_ST_RX_DATA:
                LIN_Slave_HandleRxByte(byte);
                break;

            case LIN_ST_TX_DATA:
            case LIN_ST_WAIT_BREAK:
            default:
                break;
        }
    }
}

/*******************************************************************************
 * Public API
 ******************************************************************************/

uint8_t LIN_Slave_CalcChecksum(uint8_t pid,
                               const uint8_t *data,
                               uint8_t length,
                               lin_slave_checksum_t csType)
{
    uint16_t sum = 0U;
    uint8_t i;

    if (data == NULL)
    {
        return 0U;
    }

    if (csType == LIN_SLAVE_CHECKSUM_ENHANCED)
    {
        sum = pid;
    }

    for (i = 0U; i < length; i++)
    {
        sum = (uint16_t)(sum + data[i]);
        if (sum >= 256U)
        {
            sum = (uint16_t)((sum & 0xFFU) + 1U);
        }
    }

    return (uint8_t)(~sum);
}

bool LIN_Slave_CheckPidParity(uint8_t pid)
{
    return (LIN_Slave_MakePid((uint8_t)(pid & 0x3FU)) == pid);
}

uint8_t LIN_Slave_MakePid(uint8_t frameId)
{
    uint8_t id = (uint8_t)(frameId & 0x3FU);
    uint8_t id0 = (uint8_t)((id >> 0) & 0x01U);
    uint8_t id1 = (uint8_t)((id >> 1) & 0x01U);
    uint8_t id2 = (uint8_t)((id >> 2) & 0x01U);
    uint8_t id3 = (uint8_t)((id >> 3) & 0x01U);
    uint8_t id4 = (uint8_t)((id >> 4) & 0x01U);
    uint8_t id5 = (uint8_t)((id >> 5) & 0x01U);
    uint8_t p0 = (uint8_t)(id0 ^ id1 ^ id2 ^ id3);
    uint8_t p1 = (uint8_t)(0x01U ^ (id1 ^ id3 ^ id4 ^ id5));

    return (uint8_t)((p1 << 7) | (p0 << 6) | id);
}

void LIN_Slave_SetCallbacks(const lin_slave_callbacks_t *callbacks)
{
    if (callbacks != NULL)
    {
        s_cb = *callbacks;
    }
    else
    {
        s_cb.headerIndication = NULL;
        s_cb.rxIndication = NULL;
        s_cb.txConfirmation = NULL;
        s_cb.errorIndication = NULL;
    }
}

bool LIN_Slave_SetBaudRate(uint32_t baudRate)
{
    bool ok;
    LPUART_Type *base = s_linBase;

    if (s_state == LIN_ST_UNINIT)
    {
        return false;
    }

    LIN_Hw_WriteTe(base, false);
    LIN_Hw_WriteRe(base, false);
    ok = LIN_Slave_ConfigBaud(baudRate);
    LIN_Hw_WriteTe(base, true);
    LIN_Hw_WriteRe(base, true);
    LIN_Slave_GotoWaitBreak();
    return ok;
}

void LIN_Slave_Abort(void)
{
    if (s_state != LIN_ST_UNINIT)
    {
        LIN_Slave_GotoWaitBreak();
    }
}

void LIN_Slave_MainFunction(void)
{
    if ((s_state == LIN_ST_UNINIT) || (!s_timeoutArmed))
    {
        return;
    }

    if (s_timeoutMs > 0U)
    {
        s_timeoutMs--;
        return;
    }

    s_timeoutArmed = false;
    LIN_Slave_ReportError(LIN_SLAVE_ERR_TIMEOUT);
    LIN_Slave_GotoWaitBreak();
}

void LIN_Slave_Init(const lin_slave_config_t *config)
{
    LPUART_Type *base = s_linBase;
    uint32_t baud = LIN_SLAVE_DEFAULT_BAUD;

    if (config != NULL)
    {
        if (config->baudRate != 0U)
        {
            baud = config->baudRate;
        }
        s_cb = config->callbacks;
    }
    else
    {
        s_cb.headerIndication = NULL;
        s_cb.rxIndication = NULL;
        s_cb.txConfirmation = NULL;
        s_cb.errorIndication = NULL;
    }

    /* Software reset to known defaults (same idea as LPUART_Init) */
    base->BAUD = (uint32_t)((15UL << LPUART_BAUD_OSR_SHIFT) | 4UL);
    base->STAT = 0xC01FC000U; /* clear w1c status flags */
    base->CTRL = 0U;
    base->MATCH = 0U;

    (void)LIN_Slave_ConfigBaud(baud);

    /* 8N1 */
    base->CTRL &= ~(LPUART_CTRL_M_MASK | LPUART_CTRL_PE_MASK | LPUART_CTRL_PT_MASK);
    base->BAUD &= ~LPUART_BAUD_M10_MASK;
    base->BAUD &= ~LPUART_BAUD_SBNS_MASK;

    /* LIN break detect length (LBKDE=1) + TX break 13-bit (BRK13=1) */
    {
        uint32_t stat = base->STAT;
        stat &= ~(LPUART_STAT_LBKDIF_MASK | LIN_STAT_ERR_FLAGS);
        stat |= LPUART_STAT_LBKDE_MASK | LPUART_STAT_BRK13_MASK;
        base->STAT = stat;
    }

    LIN_Hw_EnableErrorIrq(base, true);

    INT_SYS_InstallHandler(LIN_SLAVE_LPUART_IRQn, &LIN_Slave_IRQHandler, (isr_t *)0);
    INT_SYS_SetPriority(LIN_SLAVE_LPUART_IRQn, LIN_SLAVE_IRQ_PRIORITY);
    INT_SYS_EnableIRQ(LIN_SLAVE_LPUART_IRQn);

    LIN_Hw_WriteTe(base, true);
    LIN_Hw_WriteRe(base, true);

    LIN_Slave_GotoWaitBreak();
}

void LIN_Slave_Deinit(void)
{
    LPUART_Type *base = s_linBase;

    INT_SYS_DisableIRQ(LIN_SLAVE_LPUART_IRQn);

    LIN_Hw_EnableLbkdie(base, false);
    LIN_Hw_EnableRie(base, false);
    LIN_Hw_EnableTie(base, false);
    LIN_Hw_EnableTcie(base, false);
    LIN_Hw_EnableErrorIrq(base, false);

    LIN_Hw_WriteTe(base, false);
    LIN_Hw_WriteRe(base, false);

    s_state = LIN_ST_UNINIT;
    s_timeoutArmed = false;
}
