/**
  ******************************************************************************
  * @file    usbh_ccid.h
  * @author  MCD Application Team
  * @brief   This file contains all the prototypes for the usbh_ccid.c
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2015 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Define to prevent recursive  ----------------------------------------------*/
#ifndef __USBH_CCID_H
#define __USBH_CCID_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "usbh_core.h"
#include <stdint.h>

/** @addtogroup USBH_LIB
  * @{
  */

/** @addtogroup USBH_CLASS
  * @{
  */

/** @addtogroup USBH_CCID_CLASS
  * @{
  */

/** @defgroup USBH_CCID_CORE
  * @brief This file is the Header file for usbh_ccid.c
  * @{
  */

/** @defgroup USBH_CCID_CORE_Exported_Types
  * @{
  */

/* CCID Class Codes */
#define USB_CCID_CLASS                          0x0BU

/* CCID Sub Class */
#define CCID_SUB_CLASS                          0x00U

/* CCID Protocol */
#define CCID_PROTOCOL                           0x00U

/* CCID Endpoints */
#define CCID_IN_EP                              0x81U
#define CCID_OUT_EP                             0x01U
#define CCID_INTR_EP                            0x82U

/* CCID Command Codes */
#define PC_TO_RDR_ICCPOWERON                    0x62U
#define PC_TO_RDR_ICCPOWEROFF                   0x63U
#define PC_TO_RDR_GETSLOTSTATUS                 0x65U
#define PC_TO_RDR_XFRBLOCK                      0x6FU
#define PC_TO_RDR_GETPARAMETERS                 0x6CU
#define PC_TO_RDR_RESETPARAMETERS               0x6DU
#define PC_TO_RDR_SETPARAMETERS                 0x61U
#define PC_TO_RDR_ESCAPE                        0x6BU
#define PC_TO_RDR_ICCCLOCK                      0x6EU
#define PC_TO_RDR_T0APDU                        0x6AU
#define PC_TO_RDR_SECURE                        0x69U
#define PC_TO_RDR_MECHANICAL                    0x71U
#define PC_TO_RDR_ABORT                         0x72U
#define PC_TO_RDR_SETDATARATEANDCLOCKFREQUENCY  0x73U

/* CCID Response Codes */
#define RDR_TO_PC_DATABLOCK                     0x80U
#define RDR_TO_PC_SLOTSTATUS                    0x81U
#define RDR_TO_PC_PARAMETERS                    0x82U
#define RDR_TO_PC_ESCAPE                        0x83U
#define RDR_TO_PC_DATARATEANDCLOCKFREQUENCY     0x84U

/* CCID Error Codes */
#define SLOT_ERROR_CMD_ABORTED                  0xFFU
#define SLOT_ERROR_ICC_MUTE                     0xFEU
#define SLOT_ERROR_XFR_PARITY_ERROR             0xFDU
#define SLOT_ERROR_XFR_OVERRUN                  0xFCU
#define SLOT_ERROR_HW_ERROR                     0xFBU
#define SLOT_ERROR_BAD_ATR_TS                   0xF8U
#define SLOT_ERROR_BAD_ATR_TCK                  0xF7U
#define SLOT_ERROR_ICC_PROTOCOL_NOT_SUPPORTED   0xF6U
#define SLOT_ERROR_ICC_CLASS_NOT_SUPPORTED      0xF5U
#define SLOT_ERROR_PROCEDURE_BYTE_CONFLICT      0xF4U
#define SLOT_ERROR_DEACTIVATED_PROTOCOL         0xF3U
#define SLOT_ERROR_BUSY_WITH_AUTO_SEQUENCE      0xF2U
#define SLOT_ERROR_PIN_TIMEOUT                  0xF0U
#define SLOT_ERROR_PIN_CANCELLED                0xEFU
#define SLOT_ERROR_CMD_SLOT_BUSY                0xE0U

/* Bulk Message Header Size */
#define CCID_MESSAGE_HEADER_SIZE                10U

/* Maximum CCID Message Size */
#define CCID_MAX_MESSAGE_SIZE                   271U

/* CCID Slot States */
#define CCID_SLOT_STATUS_ICC_PRESENT_ACTIVE     0x00U
#define CCID_SLOT_STATUS_ICC_PRESENT_INACTIVE   0x01U
#define CCID_SLOT_STATUS_ICC_NOT_PRESENT        0x02U

/* CCID Command Status */
#define CCID_COMMAND_STATUS_NO_ERROR            0x00U
#define CCID_COMMAND_STATUS_FAILED              0x01U
#define CCID_COMMAND_STATUS_TIME_EXT            0x02U

typedef enum
{
  CCID_INIT = 0,
  CCID_IDLE,
  CCID_GET_DESCRIPTOR,
  CCID_ICC_POWER_ON,
  CCID_ICC_POWER_OFF,
  CCID_GET_SLOT_STATUS,
  CCID_XFR_BLOCK,
  CCID_GET_PARAMETERS,
  CCID_SET_PARAMETERS,
  CCID_ESCAPE,
  CCID_ERROR,
  CCID_UNRECOVERED_ERROR
}
CCID_StateTypeDef;

typedef enum
{
  CCID_OK,
  CCID_NOT_READY,
  CCID_ERROR_STATE,
  CCID_BUSY
}
CCID_ErrorTypeDef;

typedef enum
{
  CCID_REQ_IDLE = 0,
  CCID_REQ_GET_DATA_RATES,
  CCID_REQ_ERROR
}
CCID_ReqStateTypeDef;

/* CCID Bulk-Out Message */
typedef struct
{
  uint8_t   bMessageType;      /* Message type */
  uint32_t  dwLength;          /* Length of data field */
  uint8_t   bSlot;             /* Slot number */
  uint8_t   bSeq;              /* Sequence number */
  uint8_t   bSpecific_0;       /* Message specific data */
  uint8_t   bSpecific_1;       /* Message specific data */
  uint8_t   bSpecific_2;       /* Message specific data */
  uint8_t   abData[CCID_MAX_MESSAGE_SIZE - CCID_MESSAGE_HEADER_SIZE]; /* Data field */
} CCID_BulkOut_DataTypeDef;

/* CCID Bulk-In Message */
typedef struct
{
  uint8_t   bMessageType;      /* Message type */
  uint32_t  dwLength;          /* Length of data field */
  uint8_t   bSlot;             /* Slot number */
  uint8_t   bSeq;              /* Sequence number */
  uint8_t   bStatus;           /* Slot status */
  uint8_t   bError;            /* Slot error */
  uint8_t   bSpecific;         /* Message specific data */
  uint8_t   abData[CCID_MAX_MESSAGE_SIZE - CCID_MESSAGE_HEADER_SIZE]; /* Data field */
} CCID_BulkIn_DataTypeDef;

/* CCID Interrupt-In Message */
typedef struct
{
  uint8_t   bMessageType;      /* Message type */
  uint8_t   bmSlotICCState;    /* Slot ICC state */
} CCID_Interrupt_DataTypeDef;

/* CCID Class Descriptor */
typedef struct
{
  uint8_t   bLength;
  uint8_t   bDescriptorType;
  uint16_t  bcdCCID;
  uint8_t   bMaxSlotIndex;
  uint8_t   bVoltageSupport;
  uint32_t  dwProtocols;
  uint32_t  dwDefaultClock;
  uint32_t  dwMaximumClock;
  uint8_t   bNumClockSupported;
  uint32_t  dwDataRate;
  uint32_t  dwMaxDataRate;
  uint8_t   bNumDataRatesSupported;
  uint32_t  dwMaxIFSD;
  uint32_t  dwSynchProtocols;
  uint32_t  dwMechanical;
  uint32_t  dwFeatures;
  uint32_t  dwMaxCCIDMessageLength;
  uint8_t   bClassGetResponse;
  uint8_t   bClassEnvelope;
  uint16_t  wLcdLayout;
  uint8_t   bPINSupport;
  uint8_t   bMaxCCIDBusySlots;
} CCID_DescriptorTypeDef;

/* CCID Protocol Data Structure for T=0 */
typedef struct
{
  uint8_t   bmFindexDindex;    /* Frequency and baud rate index */
  uint8_t   bmTCCKST0;         /* Transmission control code */
  uint8_t   bGuardTimeT0;      /* Guard time for T=0 */
  uint8_t   bWaitingIntegerT0; /* Waiting time integer for T=0 */
  uint8_t   bClockStop;        /* Clock stop mode */
} CCID_ProtocolT0_TypeDef;

/* CCID Protocol Data Structure for T=1 */
typedef struct
{
  uint8_t   bmFindexDindex;    /* Frequency and baud rate index */
  uint8_t   bmTCCKST1;         /* Transmission control code */
  uint8_t   bGuardTimeT1;      /* Guard time for T=1 */
  uint8_t   bWaitingIntegerT1; /* Waiting time integer for T=1 */
  uint8_t   bClockStop;        /* Clock stop mode */
  uint8_t   bIFSC;             /* Information field size card */
  uint8_t   bNadValue;         /* Node address value */
} CCID_ProtocolT1_TypeDef;

/* Structure for CCID process */
typedef struct _CCID_Process
{
  uint8_t                   InPipe;
  uint8_t                   OutPipe;
  uint8_t                   InterruptPipe;
  uint8_t                   OutEp;
  uint8_t                   InEp;
  uint8_t                   InterruptEp;
  uint16_t                  OutEpSize;
  uint16_t                  InEpSize;
  uint16_t                  InterruptEpSize;
  CCID_StateTypeDef         state;
  CCID_ErrorTypeDef         error;
  CCID_ReqStateTypeDef      req_state;
  CCID_ReqStateTypeDef      prev_req_state;
  uint8_t                   bSeq;
  uint8_t                   MaxSlotIndex;
  uint8_t                   VoltageLevelsSupported;
  uint32_t                  SupportedProtocols;
  CCID_DescriptorTypeDef    ccid_desc;
  CCID_BulkOut_DataTypeDef  bulk_out_message;
  CCID_BulkIn_DataTypeDef   bulk_in_message;
  CCID_Interrupt_DataTypeDef interrupt_message;
  uint8_t                   slot_status[16];  /* Support up to 16 slots */
  uint32_t                  timer;
}
CCID_HandleTypeDef;

/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Exported_Defines
  * @{
  */

/* CCID Class specific requests */
#define CCID_ABORT                              0x01U
#define CCID_GET_CLOCK_FREQUENCIES              0x02U
#define CCID_GET_DATA_RATES                     0x03U

/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Exported_Macros
  * @{
  */
/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Exported_Variables
  * @{
  */
extern USBH_ClassTypeDef  USBH_ccid;
#define USBH_CCID_CLASS    &USBH_ccid

/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Exported_FunctionsPrototype
  * @{
  */

/* CCID Core Functions */
uint8_t USBH_CCID_IsReady(USBH_HandleTypeDef *phost);
uint8_t USBH_CCID_GetSlotStatus(USBH_HandleTypeDef *phost, uint8_t slot);

/* CCID Command Functions */
USBH_StatusTypeDef USBH_CCID_IccPowerOn(USBH_HandleTypeDef *phost, uint8_t slot, 
                                         uint8_t voltage, uint8_t *atr, uint8_t *atr_len);

USBH_StatusTypeDef USBH_CCID_IccPowerOff(USBH_HandleTypeDef *phost, uint8_t slot);

USBH_StatusTypeDef USBH_CCID_XfrBlock(USBH_HandleTypeDef *phost, uint8_t slot,
                                       uint8_t *send_buf, uint16_t send_len,
                                       uint8_t *recv_buf, uint16_t *recv_len,
                                       uint16_t timeout);

USBH_StatusTypeDef USBH_CCID_GetParameters(USBH_HandleTypeDef *phost, uint8_t slot,
                                            uint8_t *protocol_data);

USBH_StatusTypeDef USBH_CCID_SetParameters(USBH_HandleTypeDef *phost, uint8_t slot,
                                            uint8_t protocol, uint8_t *protocol_data);

USBH_StatusTypeDef USBH_CCID_Escape(USBH_HandleTypeDef *phost, uint8_t slot,
                                     uint8_t *send_buf, uint16_t send_len,
                                     uint8_t *recv_buf, uint16_t *recv_len);

/* CCID Class Specific Requests */
USBH_StatusTypeDef USBH_CCID_GetDataRates(USBH_HandleTypeDef *phost,
                                           uint32_t *data_rates, uint8_t *num_rates);

USBH_StatusTypeDef USBH_CCID_GetClockFrequencies(USBH_HandleTypeDef *phost,
                                                  uint32_t *clock_frequencies, uint8_t *num_clocks);

USBH_StatusTypeDef USBH_CCID_Abort(USBH_HandleTypeDef *phost, uint8_t slot, uint8_t seq);

/**
  * @}
  */

#ifdef __cplusplus
}
#endif

#endif  /* __USBH_CCID_H */

/**
  * @}
  */

/**
  * @}
  */

/**
  * @}
  */

/**
  * @}
  */
