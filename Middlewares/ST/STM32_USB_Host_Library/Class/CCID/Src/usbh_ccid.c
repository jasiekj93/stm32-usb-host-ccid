/**
  ******************************************************************************
  * @file    usbh_ccid.c
  * @author  MCD Application Team  
  * @brief   This file implements the CCID class driver functions
  *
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
  *  @verbatim
  *
  *          ===================================================================
  *                                CCID Class  Description
  *          ===================================================================
  *           This module manages the CCID class V1.0 following the "Universal
  *           Serial Bus Device Class: Smart Card CCID Specification Rev 1.1".
  *           This driver implements the following aspects of the specification:
  *             - Device descriptor management
  *             - Configuration descriptor management
  *             - Enumeration as CCID device with class code 0x0B
  *             - Bulk transfers for CCID commands and responses
  *             - Interrupt transfers for slot status changes
  *
  *  @endverbatim
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "usbh_ccid.h"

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
  * @brief    This file includes the CCID related functions
  * @{
  */

/** @defgroup USBH_CCID_CORE_Private_TypesDefinitions
  * @{
  */
/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Private_Defines
  * @{
  */
/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Private_Macros
  * @{
  */
/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Private_Variables
  * @{
  */
/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Private_FunctionPrototypes
  * @{
  */

static USBH_StatusTypeDef USBH_CCID_InterfaceInit(USBH_HandleTypeDef *phost);
static USBH_StatusTypeDef USBH_CCID_InterfaceDeInit(USBH_HandleTypeDef *phost);
static USBH_StatusTypeDef USBH_CCID_Process(USBH_HandleTypeDef *phost);
static USBH_StatusTypeDef USBH_CCID_ClassRequest(USBH_HandleTypeDef *phost);
static USBH_StatusTypeDef USBH_CCID_SOFProcess(USBH_HandleTypeDef *phost);
static USBH_StatusTypeDef USBH_CCID_SendCommand(USBH_HandleTypeDef *phost, 
                                                 CCID_BulkOut_DataTypeDef *cmd);
static USBH_StatusTypeDef USBH_CCID_ReceiveResponse(USBH_HandleTypeDef *phost,
                                                     CCID_BulkIn_DataTypeDef *resp);
static void USBH_CCID_PrepareHeader(CCID_BulkOut_DataTypeDef *cmd, uint8_t msg_type,
                                     uint32_t length, uint8_t slot, uint8_t seq);

USBH_ClassTypeDef  USBH_ccid =
{
  "CCID",
  USB_CCID_CLASS,
  USBH_CCID_InterfaceInit,
  USBH_CCID_InterfaceDeInit,
  USBH_CCID_ClassRequest,
  USBH_CCID_Process,
  USBH_CCID_SOFProcess,
  NULL,
};

/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Exported_Variables
  * @{
  */
/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Private_Functions
  * @{
  */

/**
  * @brief  USBH_CCID_InterfaceInit
  *         The function init the CCID class.
  * @param  phost: Host handle
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_InterfaceInit(USBH_HandleTypeDef *phost)
{
  USBH_StatusTypeDef status;
  uint8_t interface;
  CCID_HandleTypeDef *CCID_Handle;

  USBH_DbgLog("CCID: Starting interface initialization");

  interface = USBH_FindInterface(phost, phost->pActiveClass->ClassCode, CCID_SUB_CLASS, CCID_PROTOCOL);

  if ((interface == 0xFFU) || (interface >= USBH_MAX_NUM_INTERFACES))
  {
    USBH_DbgLog("CCID: Cannot Find the interface for %s class.", phost->pActiveClass->Name);
    /* Try to find interface with any sub-class and protocol for compatibility */
    interface = USBH_FindInterface(phost, phost->pActiveClass->ClassCode, 0xFF, 0xFF);
    if ((interface == 0xFFU) || (interface >= USBH_MAX_NUM_INTERFACES))
    {
      USBH_DbgLog("CCID: No compatible interface found");
      return USBH_FAIL;
    }
    else
    {
      USBH_DbgLog("CCID: Found compatible interface %d with relaxed matching", interface);
    }
  }
  else
  {
    USBH_DbgLog("CCID: Found exact interface match %d", interface);
  }

  status = USBH_SelectInterface(phost, interface);

  if (status != USBH_OK)
  {
    USBH_DbgLog("CCID: Failed to select interface");
    return USBH_FAIL;
  }

  phost->pActiveClass->pData = (CCID_HandleTypeDef *)USBH_malloc(sizeof(CCID_HandleTypeDef));
  CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;

  if (CCID_Handle == NULL)
  {
    USBH_DbgLog("CCID: Cannot allocate memory for CCID Handle");
    return USBH_FAIL;
  }

  /* Initialize CCID handler */
  (void)USBH_memset(CCID_Handle, 0, sizeof(CCID_HandleTypeDef));

  USBH_DbgLog("CCID: Interface has %d endpoints", phost->device.CfgDesc.Itf_Desc[interface].bNumEndpoints);

  /* Parse endpoints */
  for (uint8_t ep_idx = 0; ep_idx < phost->device.CfgDesc.Itf_Desc[interface].bNumEndpoints; ep_idx++)
  {
    uint8_t ep_addr = phost->device.CfgDesc.Itf_Desc[interface].Ep_Desc[ep_idx].bEndpointAddress;
    uint8_t ep_type = phost->device.CfgDesc.Itf_Desc[interface].Ep_Desc[ep_idx].bmAttributes & 0x03U;
    uint16_t ep_size = phost->device.CfgDesc.Itf_Desc[interface].Ep_Desc[ep_idx].wMaxPacketSize;

    USBH_DbgLog("CCID: EP%d: addr=0x%02X, type=%d, size=%d", ep_idx, ep_addr, ep_type, ep_size);

    if ((ep_addr & 0x80U) != 0U)  /* IN endpoint */
    {
      if (ep_type == USB_EP_TYPE_BULK)
      {
        CCID_Handle->InEp = ep_addr;
        CCID_Handle->InEpSize = ep_size;
        USBH_DbgLog("CCID: Bulk IN endpoint configured");
      }
      else if (ep_type == USB_EP_TYPE_INTR)
      {
        CCID_Handle->InterruptEp = ep_addr;
        CCID_Handle->InterruptEpSize = ep_size;
        USBH_DbgLog("CCID: Interrupt IN endpoint configured");
      }
    }
    else  /* OUT endpoint */
    {
      if (ep_type == USB_EP_TYPE_BULK)
      {
        CCID_Handle->OutEp = ep_addr;
        CCID_Handle->OutEpSize = ep_size;
        USBH_DbgLog("CCID: Bulk OUT endpoint configured");
      }
    }
  }

  CCID_Handle->state = CCID_INIT;
  CCID_Handle->error = CCID_OK;
  CCID_Handle->req_state = CCID_REQ_IDLE;
  CCID_Handle->bSeq = 0;

  /* Allocate pipes */
  if (CCID_Handle->OutEp != 0U)
  {
    CCID_Handle->OutPipe = USBH_AllocPipe(phost, CCID_Handle->OutEp);
    USBH_DbgLog("CCID: OUT pipe allocated: %d", CCID_Handle->OutPipe);
  }
  
  if (CCID_Handle->InEp != 0U)
  {
    CCID_Handle->InPipe = USBH_AllocPipe(phost, CCID_Handle->InEp);
    USBH_DbgLog("CCID: IN pipe allocated: %d", CCID_Handle->InPipe);
  }
  
  if (CCID_Handle->InterruptEp != 0U)
  {
    CCID_Handle->InterruptPipe = USBH_AllocPipe(phost, CCID_Handle->InterruptEp);
    USBH_DbgLog("CCID: Interrupt pipe allocated: %d", CCID_Handle->InterruptPipe);
  }

  /* Open pipes */
  if ((CCID_Handle->OutEp != 0U) && (CCID_Handle->OutEpSize != 0U))
  {
    (void)USBH_OpenPipe(phost, CCID_Handle->OutPipe, CCID_Handle->OutEp,
                        phost->device.address, phost->device.speed,
                        USB_EP_TYPE_BULK, CCID_Handle->OutEpSize);
    USBH_DbgLog("CCID: OUT pipe opened");
  }
  else
  {
    USBH_DbgLog("CCID: No OUT endpoint found");
    return USBH_NOT_SUPPORTED;
  }

  if ((CCID_Handle->InEp != 0U) && (CCID_Handle->InEpSize != 0U))
  {
    (void)USBH_OpenPipe(phost, CCID_Handle->InPipe, CCID_Handle->InEp,
                        phost->device.address, phost->device.speed, USB_EP_TYPE_BULK,
                        CCID_Handle->InEpSize);
    USBH_DbgLog("CCID: IN pipe opened");
  }
  else
  {
    USBH_DbgLog("CCID: No IN endpoint found");
    return USBH_NOT_SUPPORTED;
  }

  if ((CCID_Handle->InterruptEp != 0U) && (CCID_Handle->InterruptEpSize != 0U))
  {
    (void)USBH_OpenPipe(phost, CCID_Handle->InterruptPipe, CCID_Handle->InterruptEp,
                        phost->device.address, phost->device.speed, USB_EP_TYPE_INTR,
                        CCID_Handle->InterruptEpSize);
    USBH_DbgLog("CCID: Interrupt pipe opened");
  }

  /* Reset toggle bits */
  (void)USBH_LL_SetToggle(phost, CCID_Handle->InPipe, 0U);
  (void)USBH_LL_SetToggle(phost, CCID_Handle->OutPipe, 0U);
  if (CCID_Handle->InterruptPipe != 0U)
  {
    (void)USBH_LL_SetToggle(phost, CCID_Handle->InterruptPipe, 0U);
  }

  USBH_DbgLog("CCID: Interface initialization completed successfully");
  return USBH_OK;
}

/**
  * @brief  USBH_CCID_InterfaceDeInit
  *         The function DeInit the Pipes used for the CCID class.
  * @param  phost: Host handle
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_InterfaceDeInit(USBH_HandleTypeDef *phost)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;

  if (CCID_Handle->OutPipe != 0U)
  {
    (void)USBH_ClosePipe(phost, CCID_Handle->OutPipe);
    (void)USBH_FreePipe(phost, CCID_Handle->OutPipe);
    CCID_Handle->OutPipe = 0U;
  }

  if (CCID_Handle->InPipe != 0U)
  {
    (void)USBH_ClosePipe(phost, CCID_Handle->InPipe);
    (void)USBH_FreePipe(phost, CCID_Handle->InPipe);
    CCID_Handle->InPipe = 0U;
  }

  if (CCID_Handle->InterruptPipe != 0U)
  {
    (void)USBH_ClosePipe(phost, CCID_Handle->InterruptPipe);
    (void)USBH_FreePipe(phost, CCID_Handle->InterruptPipe);
    CCID_Handle->InterruptPipe = 0U;
  }

  if (phost->pActiveClass->pData != NULL)
  {
    USBH_free(phost->pActiveClass->pData);
    phost->pActiveClass->pData = NULL;
  }

  return USBH_OK;
}

/**
  * @brief  USBH_CCID_ClassRequest
  *         The function is responsible for handling Standard requests
  *         for CCID class.
  * @param  phost: Host handle
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_ClassRequest(USBH_HandleTypeDef *phost)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  /* Switch CCID REQ state machine */
  switch (CCID_Handle->req_state)
  {
    case CCID_REQ_IDLE:
      /* Get CCID class descriptor if available */
      status = USBH_OK;
      break;

    case CCID_REQ_GET_DATA_RATES:
      /* Request data rates from device */
      status = USBH_OK;
      break;

    case CCID_REQ_ERROR:
      /* Request error - retry or fail */
      status = USBH_FAIL;
      break;

    default:
      status = USBH_FAIL;
      break;
  }

  return status;
}

/**
  * @brief  USBH_CCID_Process
  *         The function is for managing state machine for CCID data transfers
  * @param  phost: Host handle
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_Process(USBH_HandleTypeDef *phost)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  switch (CCID_Handle->state)
  {
    case CCID_INIT:
      CCID_Handle->state = CCID_IDLE;
      status = USBH_OK;
      break;

    case CCID_IDLE:
      status = USBH_OK;
      break;

    case CCID_GET_DESCRIPTOR:
      /* Get class descriptor */
      status = USBH_OK;
      break;

    case CCID_ICC_POWER_ON:
      /* Power on ICC */
      status = USBH_OK;
      break;

    case CCID_ICC_POWER_OFF:
      /* Power off ICC */
      status = USBH_OK;
      break;

    case CCID_GET_SLOT_STATUS:
      /* Get slot status */
      status = USBH_OK;
      break;

    case CCID_XFR_BLOCK:
      /* Transfer block */
      status = USBH_OK;
      break;

    case CCID_GET_PARAMETERS:
      /* Get parameters */
      status = USBH_OK;
      break;

    case CCID_SET_PARAMETERS:
      /* Set parameters */
      status = USBH_OK;
      break;

    case CCID_ESCAPE:
      /* Escape command */
      status = USBH_OK;
      break;

    case CCID_ERROR:
      /* Error state */
      status = USBH_FAIL;
      break;

    case CCID_UNRECOVERED_ERROR:
      /* Unrecovered error */
      status = USBH_FAIL;
      break;

    default:
      status = USBH_FAIL;
      break;
  }

  return status;
}

/**
  * @brief  USBH_CCID_SOFProcess
  *         The function is for managing SOF callback
  * @param  phost: Host handle
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_SOFProcess(USBH_HandleTypeDef *phost)
{
  /* This function could be used for timeout management and periodic tasks */
  return USBH_OK;
}

/**
  * @brief  USBH_CCID_SendCommand
  *         Send CCID bulk-out command
  * @param  phost: Host handle
  * @param  cmd: Command data structure
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_SendCommand(USBH_HandleTypeDef *phost, 
                                                 CCID_BulkOut_DataTypeDef *cmd)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;
  uint32_t transfer_length = CCID_MESSAGE_HEADER_SIZE + cmd->dwLength;

  status = USBH_BulkSendData(phost, (uint8_t *)cmd, (uint16_t)transfer_length,
                             CCID_Handle->OutPipe, 1U);

  if (status == USBH_OK)
  {
    CCID_Handle->bSeq = cmd->bSeq;
  }

  return status;
}

/**
  * @brief  USBH_CCID_ReceiveResponse
  *         Receive CCID bulk-in response
  * @param  phost: Host handle
  * @param  resp: Response data structure
  * @retval USBH Status
  */
static USBH_StatusTypeDef USBH_CCID_ReceiveResponse(USBH_HandleTypeDef *phost,
                                                     CCID_BulkIn_DataTypeDef *resp)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  status = USBH_BulkReceiveData(phost, (uint8_t *)resp, CCID_MAX_MESSAGE_SIZE,
                                CCID_Handle->InPipe);

  return status;
}

/**
  * @brief  USBH_CCID_PrepareHeader
  *         Prepare CCID message header
  * @param  cmd: Command data structure
  * @param  msg_type: Message type
  * @param  length: Data length
  * @param  slot: Slot number
  * @param  seq: Sequence number
  * @retval None
  */
static void USBH_CCID_PrepareHeader(CCID_BulkOut_DataTypeDef *cmd, uint8_t msg_type,
                                     uint32_t length, uint8_t slot, uint8_t seq)
{
  cmd->bMessageType = msg_type;
  cmd->dwLength = length;
  cmd->bSlot = slot;
  cmd->bSeq = seq;
  cmd->bSpecific_0 = 0;
  cmd->bSpecific_1 = 0;
  cmd->bSpecific_2 = 0;
}

/**
  * @}
  */

/** @defgroup USBH_CCID_CORE_Exported_Functions
  * @{
  */

/**
  * @brief  USBH_CCID_IsReady
  *         Check if CCID device is ready
  * @param  phost: Host handle
  * @retval 1 if ready, 0 if not ready
  */
uint8_t USBH_CCID_IsReady(USBH_HandleTypeDef *phost)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;

  if (CCID_Handle == NULL)
  {
    return 0U;
  }

  return (CCID_Handle->state == CCID_IDLE) ? 1U : 0U;
}

/**
  * @brief  USBH_CCID_GetSlotStatus
  *         Get slot status
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @retval Slot status
  */
uint8_t USBH_CCID_GetSlotStatus(USBH_HandleTypeDef *phost, uint8_t slot)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;

  if ((CCID_Handle == NULL) || (slot >= 16U))
  {
    return CCID_SLOT_STATUS_ICC_NOT_PRESENT;
  }

  return CCID_Handle->slot_status[slot];
}

/**
  * @brief  USBH_CCID_IccPowerOn
  *         Power on ICC and get ATR
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @param  voltage: Voltage level (0=Auto, 1=5V, 2=3V, 3=1.8V)
  * @param  atr: Buffer to store ATR
  * @param  atr_len: ATR length (input: buffer size, output: actual ATR length)
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_IccPowerOn(USBH_HandleTypeDef *phost, uint8_t slot, 
                                         uint8_t voltage, uint8_t *atr, uint8_t *atr_len)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  if ((CCID_Handle == NULL) || (atr == NULL) || (atr_len == NULL))
  {
    return USBH_FAIL;
  }

  /* Prepare PC_to_RDR_IccPowerOn command */
  USBH_CCID_PrepareHeader(&CCID_Handle->bulk_out_message, PC_TO_RDR_ICCPOWERON,
                          0, slot, ++CCID_Handle->bSeq);
  CCID_Handle->bulk_out_message.bSpecific_0 = voltage;

  /* Send command */
  status = USBH_CCID_SendCommand(phost, &CCID_Handle->bulk_out_message);

  if (status == USBH_OK)
  {
    /* Receive response */
    status = USBH_CCID_ReceiveResponse(phost, &CCID_Handle->bulk_in_message);

    if (status == USBH_OK)
    {
      /* Check response */
      if (CCID_Handle->bulk_in_message.bMessageType == RDR_TO_PC_DATABLOCK)
      {
        if (CCID_Handle->bulk_in_message.bStatus == CCID_COMMAND_STATUS_NO_ERROR)
        {
          /* Copy ATR */
          uint32_t atr_length = CCID_Handle->bulk_in_message.dwLength;
          if (atr_length > *atr_len)
          {
            atr_length = *atr_len;
          }
          (void)USBH_memcpy(atr, CCID_Handle->bulk_in_message.abData, atr_length);
          *atr_len = (uint8_t)atr_length;

          /* Update slot status */
          CCID_Handle->slot_status[slot] = CCID_SLOT_STATUS_ICC_PRESENT_ACTIVE;
        }
        else
        {
          status = USBH_FAIL;
        }
      }
      else
      {
        status = USBH_FAIL;
      }
    }
  }

  return status;
}

/**
  * @brief  USBH_CCID_IccPowerOff
  *         Power off ICC
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_IccPowerOff(USBH_HandleTypeDef *phost, uint8_t slot)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  if (CCID_Handle == NULL)
  {
    return USBH_FAIL;
  }

  /* Prepare PC_to_RDR_IccPowerOff command */
  USBH_CCID_PrepareHeader(&CCID_Handle->bulk_out_message, PC_TO_RDR_ICCPOWEROFF,
                          0, slot, ++CCID_Handle->bSeq);

  /* Send command */
  status = USBH_CCID_SendCommand(phost, &CCID_Handle->bulk_out_message);

  if (status == USBH_OK)
  {
    /* Receive response */
    status = USBH_CCID_ReceiveResponse(phost, &CCID_Handle->bulk_in_message);

    if (status == USBH_OK)
    {
      /* Check response */
      if (CCID_Handle->bulk_in_message.bMessageType == RDR_TO_PC_SLOTSTATUS)
      {
        if (CCID_Handle->bulk_in_message.bStatus == CCID_COMMAND_STATUS_NO_ERROR)
        {
          /* Update slot status */
          CCID_Handle->slot_status[slot] = CCID_SLOT_STATUS_ICC_PRESENT_INACTIVE;
        }
        else
        {
          status = USBH_FAIL;
        }
      }
      else
      {
        status = USBH_FAIL;
      }
    }
  }

  return status;
}

/**
  * @brief  USBH_CCID_XfrBlock
  *         Exchange APDU with ICC
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @param  send_buf: Data to send
  * @param  send_len: Length of data to send
  * @param  recv_buf: Buffer for received data
  * @param  recv_len: Length of received data (input: buffer size, output: actual length)
  * @param  timeout: Timeout in milliseconds
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_XfrBlock(USBH_HandleTypeDef *phost, uint8_t slot,
                                       uint8_t *send_buf, uint16_t send_len,
                                       uint8_t *recv_buf, uint16_t *recv_len,
                                       uint16_t timeout)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  if ((CCID_Handle == NULL) || (send_buf == NULL) || (recv_buf == NULL) || (recv_len == NULL))
  {
    return USBH_FAIL;
  }

  if (send_len > (CCID_MAX_MESSAGE_SIZE - CCID_MESSAGE_HEADER_SIZE))
  {
    return USBH_FAIL;
  }

  /* Prepare PC_to_RDR_XfrBlock command */
  USBH_CCID_PrepareHeader(&CCID_Handle->bulk_out_message, PC_TO_RDR_XFRBLOCK,
                          send_len, slot, ++CCID_Handle->bSeq);
  
  /* Set timeout */
  CCID_Handle->bulk_out_message.bSpecific_0 = 0; /* BWI for T=1 */
  CCID_Handle->bulk_out_message.bSpecific_1 = (uint8_t)(timeout & 0xFFU);
  CCID_Handle->bulk_out_message.bSpecific_2 = (uint8_t)((timeout >> 8) & 0xFFU);

  /* Copy data */
  (void)USBH_memcpy(CCID_Handle->bulk_out_message.abData, send_buf, send_len);

  /* Send command */
  status = USBH_CCID_SendCommand(phost, &CCID_Handle->bulk_out_message);

  if (status == USBH_OK)
  {
    /* Receive response */
    status = USBH_CCID_ReceiveResponse(phost, &CCID_Handle->bulk_in_message);

    if (status == USBH_OK)
    {
      /* Check response */
      if (CCID_Handle->bulk_in_message.bMessageType == RDR_TO_PC_DATABLOCK)
      {
        if (CCID_Handle->bulk_in_message.bStatus == CCID_COMMAND_STATUS_NO_ERROR)
        {
          /* Copy received data */
          uint32_t recv_length = CCID_Handle->bulk_in_message.dwLength;
          if (recv_length > *recv_len)
          {
            recv_length = *recv_len;
          }
          (void)USBH_memcpy(recv_buf, CCID_Handle->bulk_in_message.abData, recv_length);
          *recv_len = (uint16_t)recv_length;
        }
        else
        {
          status = USBH_FAIL;
        }
      }
      else
      {
        status = USBH_FAIL;
      }
    }
  }

  return status;
}

/**
  * @brief  USBH_CCID_GetParameters
  *         Get current protocol parameters
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @param  protocol_data: Buffer for protocol data
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_GetParameters(USBH_HandleTypeDef *phost, uint8_t slot,
                                            uint8_t *protocol_data)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  if ((CCID_Handle == NULL) || (protocol_data == NULL))
  {
    return USBH_FAIL;
  }

  /* Prepare PC_to_RDR_GetParameters command */
  USBH_CCID_PrepareHeader(&CCID_Handle->bulk_out_message, PC_TO_RDR_GETPARAMETERS,
                          0, slot, ++CCID_Handle->bSeq);

  /* Send command */
  status = USBH_CCID_SendCommand(phost, &CCID_Handle->bulk_out_message);

  if (status == USBH_OK)
  {
    /* Receive response */
    status = USBH_CCID_ReceiveResponse(phost, &CCID_Handle->bulk_in_message);

    if (status == USBH_OK)
    {
      /* Check response */
      if (CCID_Handle->bulk_in_message.bMessageType == RDR_TO_PC_PARAMETERS)
      {
        if (CCID_Handle->bulk_in_message.bStatus == CCID_COMMAND_STATUS_NO_ERROR)
        {
          /* Copy protocol data */
          (void)USBH_memcpy(protocol_data, CCID_Handle->bulk_in_message.abData,
                           CCID_Handle->bulk_in_message.dwLength);
        }
        else
        {
          status = USBH_FAIL;
        }
      }
      else
      {
        status = USBH_FAIL;
      }
    }
  }

  return status;
}

/**
  * @brief  USBH_CCID_SetParameters
  *         Set protocol parameters
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @param  protocol: Protocol number (0=T0, 1=T1)
  * @param  protocol_data: Protocol data
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_SetParameters(USBH_HandleTypeDef *phost, uint8_t slot,
                                            uint8_t protocol, uint8_t *protocol_data)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;
  uint8_t param_len;

  if ((CCID_Handle == NULL) || (protocol_data == NULL))
  {
    return USBH_FAIL;
  }

  /* Determine parameter length based on protocol */
  param_len = (protocol == 0U) ? 5U : 7U;  /* T=0: 5 bytes, T=1: 7 bytes */

  /* Prepare PC_to_RDR_SetParameters command */
  USBH_CCID_PrepareHeader(&CCID_Handle->bulk_out_message, PC_TO_RDR_SETPARAMETERS,
                          param_len, slot, ++CCID_Handle->bSeq);
  CCID_Handle->bulk_out_message.bSpecific_0 = protocol;

  /* Copy protocol data */
  (void)USBH_memcpy(CCID_Handle->bulk_out_message.abData, protocol_data, param_len);

  /* Send command */
  status = USBH_CCID_SendCommand(phost, &CCID_Handle->bulk_out_message);

  if (status == USBH_OK)
  {
    /* Receive response */
    status = USBH_CCID_ReceiveResponse(phost, &CCID_Handle->bulk_in_message);

    if (status == USBH_OK)
    {
      /* Check response */
      if (CCID_Handle->bulk_in_message.bMessageType == RDR_TO_PC_PARAMETERS)
      {
        if (CCID_Handle->bulk_in_message.bStatus != CCID_COMMAND_STATUS_NO_ERROR)
        {
          status = USBH_FAIL;
        }
      }
      else
      {
        status = USBH_FAIL;
      }
    }
  }

  return status;
}

/**
  * @brief  USBH_CCID_Escape
  *         Send escape command
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @param  send_buf: Data to send
  * @param  send_len: Length of data to send
  * @param  recv_buf: Buffer for received data
  * @param  recv_len: Length of received data (input: buffer size, output: actual length)
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_Escape(USBH_HandleTypeDef *phost, uint8_t slot,
                                     uint8_t *send_buf, uint16_t send_len,
                                     uint8_t *recv_buf, uint16_t *recv_len)
{
  CCID_HandleTypeDef *CCID_Handle = (CCID_HandleTypeDef *) phost->pActiveClass->pData;
  USBH_StatusTypeDef status = USBH_BUSY;

  if ((CCID_Handle == NULL) || (send_buf == NULL) || (recv_buf == NULL) || (recv_len == NULL))
  {
    return USBH_FAIL;
  }

  if (send_len > (CCID_MAX_MESSAGE_SIZE - CCID_MESSAGE_HEADER_SIZE))
  {
    return USBH_FAIL;
  }

  /* Prepare PC_to_RDR_Escape command */
  USBH_CCID_PrepareHeader(&CCID_Handle->bulk_out_message, PC_TO_RDR_ESCAPE,
                          send_len, slot, ++CCID_Handle->bSeq);

  /* Copy data */
  (void)USBH_memcpy(CCID_Handle->bulk_out_message.abData, send_buf, send_len);

  /* Send command */
  status = USBH_CCID_SendCommand(phost, &CCID_Handle->bulk_out_message);

  if (status == USBH_OK)
  {
    /* Receive response */
    status = USBH_CCID_ReceiveResponse(phost, &CCID_Handle->bulk_in_message);

    if (status == USBH_OK)
    {
      /* Check response */
      if (CCID_Handle->bulk_in_message.bMessageType == RDR_TO_PC_ESCAPE)
      {
        if (CCID_Handle->bulk_in_message.bStatus == CCID_COMMAND_STATUS_NO_ERROR)
        {
          /* Copy received data */
          uint32_t recv_length = CCID_Handle->bulk_in_message.dwLength;
          if (recv_length > *recv_len)
          {
            recv_length = *recv_len;
          }
          (void)USBH_memcpy(recv_buf, CCID_Handle->bulk_in_message.abData, recv_length);
          *recv_len = (uint16_t)recv_length;
        }
        else
        {
          status = USBH_FAIL;
        }
      }
      else
      {
        status = USBH_FAIL;
      }
    }
  }

  return status;
}

/**
  * @brief  USBH_CCID_GetDataRates
  *         Get supported data rates
  * @param  phost: Host handle
  * @param  data_rates: Buffer for data rates array
  * @param  num_rates: Number of data rates (input: buffer size, output: actual count)
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_GetDataRates(USBH_HandleTypeDef *phost,
                                           uint32_t *data_rates, uint8_t *num_rates)
{
  USBH_StatusTypeDef status = USBH_BUSY;
  uint8_t buffer[64];
  uint16_t length = sizeof(buffer);

  if ((data_rates == NULL) || (num_rates == NULL))
  {
    return USBH_FAIL;
  }

  /* Send GET_DATA_RATES class-specific request */
  phost->Control.setup.b.bmRequestType = USB_H2D | USB_REQ_TYPE_CLASS | USB_REQ_RECIPIENT_INTERFACE;
  phost->Control.setup.b.bRequest = CCID_GET_DATA_RATES;
  phost->Control.setup.b.wValue.w = 0U;
  phost->Control.setup.b.wIndex.w = 0U; /* Interface number */
  phost->Control.setup.b.wLength.w = length;

  status = USBH_CtlReq(phost, buffer, length);

  if (status == USBH_OK)
  {
    /* Parse returned data rates */
    uint8_t count = 0;
    for (uint16_t i = 0; (i + 3U) < length && count < *num_rates; i += 4U)
    {
      data_rates[count] = (uint32_t)buffer[i] |
                         ((uint32_t)buffer[i + 1U] << 8) |
                         ((uint32_t)buffer[i + 2U] << 16) |
                         ((uint32_t)buffer[i + 3U] << 24);
      count++;
    }
    *num_rates = count;
  }

  return status;
}

/**
  * @brief  USBH_CCID_GetClockFrequencies
  *         Get supported clock frequencies
  * @param  phost: Host handle
  * @param  clock_frequencies: Buffer for clock frequencies array
  * @param  num_clocks: Number of clock frequencies (input: buffer size, output: actual count)
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_GetClockFrequencies(USBH_HandleTypeDef *phost,
                                                  uint32_t *clock_frequencies, uint8_t *num_clocks)
{
  USBH_StatusTypeDef status = USBH_BUSY;
  uint8_t buffer[64];
  uint16_t length = sizeof(buffer);

  if ((clock_frequencies == NULL) || (num_clocks == NULL))
  {
    return USBH_FAIL;
  }

  /* Send GET_CLOCK_FREQUENCIES class-specific request */
  phost->Control.setup.b.bmRequestType = USB_H2D | USB_REQ_TYPE_CLASS | USB_REQ_RECIPIENT_INTERFACE;
  phost->Control.setup.b.bRequest = CCID_GET_CLOCK_FREQUENCIES;
  phost->Control.setup.b.wValue.w = 0U;
  phost->Control.setup.b.wIndex.w = 0U; /* Interface number */
  phost->Control.setup.b.wLength.w = length;

  status = USBH_CtlReq(phost, buffer, length);

  if (status == USBH_OK)
  {
    /* Parse returned clock frequencies */
    uint8_t count = 0;
    for (uint16_t i = 0; (i + 3U) < length && count < *num_clocks; i += 4U)
    {
      clock_frequencies[count] = (uint32_t)buffer[i] |
                                ((uint32_t)buffer[i + 1U] << 8) |
                                ((uint32_t)buffer[i + 2U] << 16) |
                                ((uint32_t)buffer[i + 3U] << 24);
      count++;
    }
    *num_clocks = count;
  }

  return status;
}

/**
  * @brief  USBH_CCID_Abort
  *         Abort current command
  * @param  phost: Host handle
  * @param  slot: Slot number
  * @param  seq: Sequence number of command to abort
  * @retval USBH Status
  */
USBH_StatusTypeDef USBH_CCID_Abort(USBH_HandleTypeDef *phost, uint8_t slot, uint8_t seq)
{
  USBH_StatusTypeDef status = USBH_BUSY;

  /* Send ABORT class-specific request */
  phost->Control.setup.b.bmRequestType = USB_H2D | USB_REQ_TYPE_CLASS | USB_REQ_RECIPIENT_INTERFACE;
  phost->Control.setup.b.bRequest = CCID_ABORT;
  phost->Control.setup.b.wValue.w = (uint16_t)((slot << 8) | seq);
  phost->Control.setup.b.wIndex.w = 0U; /* Interface number */
  phost->Control.setup.b.wLength.w = 0U;

  status = USBH_CtlReq(phost, NULL, 0U);

  return status;
}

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

/**
  * @}
  */
