/* ###################################################################
**     Filename    : main.c
**     Processor   : S32K14x
**     Abstract    :
**         Main module.
** ###################################################################*/

#include "Cpu.h"
#include "bootloader_main.h"
#include "user_config.h"
#include "timer_hal.h"

#ifdef EN_LIN_SLAVE
#include "lin_slave_bsp.h"
#endif

volatile int exit_code = 0;

void LPTMR_ISR(void)
{
	LPTMR_DRV_ClearCompareFlag(INST_LPTMR1);
	TIMER_HAL_1msPeriod();
}

#ifndef EN_LIN_SLAVE
/* -------------------- CAN / CANFD path (original) -------------------- */
can_message_t g_RXCANMsg;

void CAN_ISR_Callback(uint32_t instance,
        can_event_t eventType,
        uint32_t objIdx,
        void *driverState)
{
	(void)instance;
	(void)objIdx;
	(void)driverState;

	if(CAN_EVENT_RX_COMPLETE == eventType)
	{
		TP_DriverWriteDataInTP(g_RXCANMsg.id, g_RXCANMsg.length, g_RXCANMsg.data);
		CAN_Receive(&can_pal1_instance, 1, &g_RXCANMsg);
	}
	else if(CAN_EVENT_TX_COMPLETE == eventType)
	{
		TP_DoTxMsgSuccesfulCallback();
	}
	else
	{}
}

void AbortTransferMsg(void)
{
	CAN_AbortTransfer(&can_pal1_instance, 2u);
}

#define CAN_MSG_TYPE (CAN_MSG_ID_STD)
#define RX_MAILBOX_ID (1u)
#define TX_MAILBOX_ID (2u)

const can_buff_config_t RXCANMsgConfig =
{
	.enableFD = true,
	.enableBRS = true,
	.fdPadding = true,
	.idType = CAN_MSG_TYPE,
	.isRemote = false
};

const can_buff_config_t TXCANMsgConfig =
{
	.enableFD = false,
	.enableBRS = false,
	.fdPadding = false,
	.idType = CAN_MSG_TYPE,
	.isRemote = false
};

void SendMsg(void)
{
	can_message_t txMsg;
	uint32 msgId = 0u;
	uint32 msgLen = 0u;
	status_t status = STATUS_SUCCESS;

	status = CAN_GetTransferStatus(&can_pal1_instance, TX_MAILBOX_ID);
	if(STATUS_SUCCESS == status)
	{
		if(TRUE == TP_DriverReadDataFromTP(sizeof(txMsg.data), txMsg.data, &msgId, &msgLen))
		{
			txMsg.id = msgId;
			txMsg.length = (uint8)msgLen;
			CAN_ConfigTxBuff(&can_pal1_instance, TX_MAILBOX_ID, &TXCANMsgConfig);
			CAN_Send(&can_pal1_instance, TX_MAILBOX_ID, &txMsg);
		}
	}
}
#else
/* -------------------- LIN slave path -------------------- */
void AbortTransferMsg(void)
{
	LIN_BSP_Abort();
}
#endif /* !EN_LIN_SLAVE */

static void BSP_init(void)
{
	CLOCK_SYS_Init(&g_clockManConfigsArr, CLOCK_MANAGER_CONFIG_CNT,
	               &g_clockManCallbacksArr, CLOCK_MANAGER_CALLBACK_CNT);
	CLOCK_SYS_UpdateConfiguration(0U, CLOCK_MANAGER_POLICY_AGREEMENT);

	/* Includes PTD6/PTD7 ALT2 = LPUART2 for EVB LIN PHY */
	PINS_DRV_Init(NUM_OF_CONFIGURED_PINS, g_pin_mux_InitConfigArr);

	LPTMR_DRV_Init(INST_LPTMR1, &lpTmr1_config0, false);
	INT_SYS_InstallHandler(LPTMR0_IRQn, &LPTMR_ISR, NULL);
	INT_SYS_EnableIRQ(LPTMR0_IRQn);
	LPTMR_DRV_StartCounter(INST_LPTMR1);

#ifdef EN_LIN_SLAVE
	/* LPUART2 LIN LLD + LinIf_Init() */
	LIN_BSP_Init();
#else
	CAN_Init(&can_pal1_instance, &can_pal1_Config0);
	CAN_InstallEventCallback(&can_pal1_instance, &CAN_ISR_Callback, NULL);
	CAN_Receive(&can_pal1_instance, RX_MAILBOX_ID, &g_RXCANMsg);
	CAN_ConfigRxBuff(&can_pal1_instance, RX_MAILBOX_ID, &RXCANMsgConfig, RX_FUN_ID);
	CAN_SetRxFilter(&can_pal1_instance, RXCANMsgConfig.idType, RX_MAILBOX_ID, RX_ID_MASK);
	CAN_ConfigTxBuff(&can_pal1_instance, TX_MAILBOX_ID, &TXCANMsgConfig);
	INT_SYS_EnableIRQ(CAN0_ORed_0_15_MB_IRQn);
#endif

	INT_SYS_EnableIRQGlobal();

	InitFlash();
}

int main(void)
{
#ifdef PEX_RTOS_INIT
	PEX_RTOS_INIT();
#endif

	BOOTLOADER_MAIN_Init(&BSP_init, &AbortTransferMsg);

#ifdef EN_LIN_SLAVE
	APP_DebugPrintf("\nS32K146 LIN slave ready (LPUART2 PTD6/PTD7). Port LinIf and run.\n");
#else
	APP_DebugPrintf("\nWelcome enter S32K146 CAN/CAN FD bootloader!\n");
#endif

	for(;;)
	{
		BOOTLOADER_MAIN_Demo();

#ifndef EN_LIN_SLAVE
		SendMsg();
#endif
	}

#ifdef PEX_RTOS_START
	PEX_RTOS_START();
#endif
	for(;;) {
		if(exit_code != 0) {
			break;
		}
	}
	return exit_code;
}
