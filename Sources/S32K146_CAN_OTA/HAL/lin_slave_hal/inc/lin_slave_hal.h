/*
 * LIN Slave low-level driver (LLD) for S32K146HFVLQ.
 *
 * Hardware: LPUART2 + LIN break detect (LBKDE/LBKDIF).
 * Pins (S32K146EVB TJA1027): PTD6 = RX, PTD7 = TX (not PTC6/7 OpenSDA).
 * Scope: break / sync / PID / data / checksum only.
 * LINIF / schedule / diagnostic NAD handling is out of scope (user provided).
 *
 * Typical call sequence:
 *   1) CLOCK_SYS + PINS_DRV already done (PTD6/PTD7 ALT2 = LPUART2)
 *   2) LIN_Slave_Init(&cfg)
 *   3) In HeaderIndication: fill response type / length / buffer / checksum
 *   4) Call LIN_Slave_MainFunction() every 1 ms (timeout recovery)
 */

#ifndef LIN_SLAVE_HAL_H
#define LIN_SLAVE_HAL_H

#include "lin_slave_hal_cfg.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * Types
 ******************************************************************************/

/*! Frame response direction decided by LINIF after PID is received */
typedef enum
{
    LIN_SLAVE_RESPONSE_IGNORE = 0, /*!< PID not for this node — discard */
    LIN_SLAVE_RESPONSE_RX,         /*!< Master publishes — slave receives */
    LIN_SLAVE_RESPONSE_TX          /*!< Slave publishes — slave transmits */
} lin_slave_response_t;

/*! Checksum model (ISO 17987 / LIN 2.x) */
typedef enum
{
    LIN_SLAVE_CHECKSUM_CLASSIC = 0, /*!< data only (diag 0x3C/0x3D usually) */
    LIN_SLAVE_CHECKSUM_ENHANCED     /*!< PID + data */
} lin_slave_checksum_t;

/*! Driver / frame errors reported to upper layer */
typedef enum
{
    LIN_SLAVE_ERR_NONE = 0,
    LIN_SLAVE_ERR_SYNC,           /*!< Sync byte != 0x55 */
    LIN_SLAVE_ERR_PID_PARITY,     /*!< PID parity bits invalid */
    LIN_SLAVE_ERR_CHECKSUM,       /*!< Response checksum mismatch */
    LIN_SLAVE_ERR_FRAMING,        /*!< UART framing / noise / overrun */
    LIN_SLAVE_ERR_TIMEOUT,        /*!< Response incomplete before timeout */
    LIN_SLAVE_ERR_BUSY            /*!< Unexpected byte while idle/processing */
} lin_slave_error_t;

/*!
 * @brief Header indication (PID received, sync OK).
 *
 * LINIF must set:
 *   - *respType : IGNORE / RX / TX
 *   - *length   : 1..8 (ignored if IGNORE)
 *   - *data     : buffer pointer (RX: write target; TX: read source)
 *   - *csType   : classic / enhanced
 *
 * Callback runs in LPUART IRQ context — keep it short.
 */
typedef void (*lin_slave_header_indication_t)(uint8_t pid,
                                              lin_slave_response_t *respType,
                                              uint8_t *length,
                                              uint8_t **data,
                                              lin_slave_checksum_t *csType);

/*! RX response complete (checksum OK). IRQ context. */
typedef void (*lin_slave_rx_indication_t)(uint8_t pid,
                                          const uint8_t *data,
                                          uint8_t length);

/*! TX response complete. IRQ context. */
typedef void (*lin_slave_tx_confirmation_t)(uint8_t pid);

/*! Error indication. IRQ or MainFunction context. */
typedef void (*lin_slave_error_indication_t)(uint8_t pid, lin_slave_error_t error);

/*! Runtime callbacks installed by LINIF */
typedef struct
{
    lin_slave_header_indication_t  headerIndication;
    lin_slave_rx_indication_t      rxIndication;
    lin_slave_tx_confirmation_t    txConfirmation;
    lin_slave_error_indication_t   errorIndication;
} lin_slave_callbacks_t;

/*! Init configuration */
typedef struct
{
    uint32_t              baudRate;   /*!< e.g. 19200 */
    lin_slave_callbacks_t callbacks;
} lin_slave_config_t;

/*******************************************************************************
 * API
 ******************************************************************************/

/*!
 * @brief Initialize LIN slave on LPUART2 (break detect + IRQ).
 * @note  Does not touch FlexCAN / CANFD. Uses EVB LIN pins PTD6/PTD7.
 */
void LIN_Slave_Init(const lin_slave_config_t *config);

/*! @brief De-init LPUART LIN mode and disable IRQ. */
void LIN_Slave_Deinit(void);

/*!
 * @brief Change baud rate (transmitter/receiver briefly disabled).
 * @return true on success
 */
bool LIN_Slave_SetBaudRate(uint32_t baudRate);

/*!
 * @brief Install / replace callbacks after init (optional).
 */
void LIN_Slave_SetCallbacks(const lin_slave_callbacks_t *callbacks);

/*!
 * @brief 1 ms tick helper — call from LPTMR / SysTick for frame timeout.
 */
void LIN_Slave_MainFunction(void);

/*!
 * @brief Abort current frame and return to break-wait state.
 */
void LIN_Slave_Abort(void);

/*!
 * @brief Compute LIN checksum (exposed for LINIF unit tests).
 * @param pid      Protected ID (used only for enhanced)
 * @param data     Payload
 * @param length   1..8
 * @param csType   classic / enhanced
 */
uint8_t LIN_Slave_CalcChecksum(uint8_t pid,
                               const uint8_t *data,
                               uint8_t length,
                               lin_slave_checksum_t csType);

/*!
 * @brief Validate PID parity bits.
 * @return true if P0/P1 match ID[5:0]
 */
bool LIN_Slave_CheckPidParity(uint8_t pid);

/*!
 * @brief Build protected ID from 6-bit frame ID (adds P0/P1).
 * @param frameId 0..0x3F
 */
uint8_t LIN_Slave_MakePid(uint8_t frameId);

/*! @brief Extract 6-bit frame ID from protected ID. */
static inline uint8_t LIN_Slave_GetFrameId(uint8_t pid)
{
    return (uint8_t)(pid & 0x3FU);
}

#ifdef __cplusplus
}
#endif

#endif /* LIN_SLAVE_HAL_H */
