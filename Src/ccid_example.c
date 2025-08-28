/**
  ******************************************************************************
  * @file    ccid_example.c
  * @author  MCD Application Team
  * @brief   CCID Host usage example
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

/* Includes ------------------------------------------------------------------*/
#include "usbh_core.h"
#include "usbh_ccid.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
USBH_HandleTypeDef hUsbHostFS;

/* Private function prototypes -----------------------------------------------*/
static void CCID_ProcessExample(USBH_HandleTypeDef *phost);
static void CCID_PrintATR(uint8_t *atr, uint8_t atr_len);

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  CCID Example Main function
  * @param  None
  * @retval None
  */
void CCID_Example_Main(void)
{
  /* Init host Library, add supported class and start the library */
  USBH_Init(&hUsbHostFS, NULL, 0);
  USBH_RegisterClass(&hUsbHostFS, USBH_CCID_CLASS);
  USBH_Start(&hUsbHostFS);

  /* Main application loop */
  while (1)
  {
    /* USBH background task */
    USBH_Process(&hUsbHostFS);

    /* CCID example process */
    CCID_ProcessExample(&hUsbHostFS);
  }
}

/**
  * @brief  CCID Process Example
  * @param  phost: Host handle
  * @retval None
  */
static void CCID_ProcessExample(USBH_HandleTypeDef *phost)
{
  static uint8_t ccid_example_state = 0;
  static uint8_t atr_buffer[32];
  static uint8_t atr_length;
  static uint8_t apdu_command[] = {0x00, 0xA4, 0x04, 0x00, 0x00}; /* SELECT command */
  static uint8_t apdu_response[256];
  static uint16_t response_length;
  
  switch (phost->gState)
  {
    case HOST_CLASS:
      switch (ccid_example_state)
      {
        case 0: /* Check if CCID is ready */
          if (USBH_CCID_IsReady(phost) == 1U)
          {
            USBH_UsrLog("CCID device connected and ready");
            ccid_example_state = 1;
          }
          break;

        case 1: /* Power on ICC and get ATR */
          atr_length = sizeof(atr_buffer);
          if (USBH_CCID_IccPowerOn(phost, 0, 0, atr_buffer, &atr_length) == USBH_OK)
          {
            USBH_UsrLog("ICC powered on successfully");
            CCID_PrintATR(atr_buffer, atr_length);
            ccid_example_state = 2;
          }
          else
          {
            USBH_UsrLog("Failed to power on ICC");
            ccid_example_state = 0xFF; /* Error state */
          }
          break;

        case 2: /* Send APDU command */
          response_length = sizeof(apdu_response);
          if (USBH_CCID_XfrBlock(phost, 0, apdu_command, sizeof(apdu_command),
                                 apdu_response, &response_length, 1000) == USBH_OK)
          {
            USBH_UsrLog("APDU exchange successful, response length: %d", response_length);
            
            /* Print response */
            USBH_UsrLog("Response:");
            for (uint16_t i = 0; i < response_length; i++)
            {
              printf("0x%02X ", apdu_response[i]);
              if ((i + 1) % 16 == 0) printf("\n");
            }
            printf("\n");
            
            ccid_example_state = 3;
          }
          else
          {
            USBH_UsrLog("APDU exchange failed");
            ccid_example_state = 0xFF; /* Error state */
          }
          break;

        case 3: /* Get current parameters */
          {
            uint8_t protocol_data[16];
            if (USBH_CCID_GetParameters(phost, 0, protocol_data) == USBH_OK)
            {
              USBH_UsrLog("Protocol parameters retrieved successfully");
              ccid_example_state = 4;
            }
            else
            {
              USBH_UsrLog("Failed to get protocol parameters");
              ccid_example_state = 0xFF;
            }
          }
          break;

        case 4: /* Power off ICC */
          if (USBH_CCID_IccPowerOff(phost, 0) == USBH_OK)
          {
            USBH_UsrLog("ICC powered off successfully");
            ccid_example_state = 5;
          }
          else
          {
            USBH_UsrLog("Failed to power off ICC");
            ccid_example_state = 0xFF;
          }
          break;

        case 5: /* Example complete */
          USBH_UsrLog("CCID example completed successfully");
          ccid_example_state = 0xFF; /* Stay in final state */
          break;

        case 0xFF: /* Error or final state */
          /* Stay here */
          break;

        default:
          ccid_example_state = 0;
          break;
      }
      break;

    case HOST_USER_CONNECTION:
      ccid_example_state = 0;
      break;

    case HOST_USER_DISCONNECTION:
      USBH_UsrLog("CCID device disconnected");
      ccid_example_state = 0;
      break;

    default:
      break;
  }
}

/**
  * @brief  Print ATR (Answer to Reset)
  * @param  atr: ATR buffer
  * @param  atr_len: ATR length
  * @retval None
  */
static void CCID_PrintATR(uint8_t *atr, uint8_t atr_len)
{
  USBH_UsrLog("ATR received (%d bytes):", atr_len);
  for (uint8_t i = 0; i < atr_len; i++)
  {
    printf("0x%02X ", atr[i]);
  }
  printf("\n");

  /* Basic ATR analysis */
  if (atr_len > 0)
  {
    USBH_UsrLog("Initial byte (TS): 0x%02X", atr[0]);
    if (atr[0] == 0x3B)
    {
      USBH_UsrLog("Direct convention");
    }
    else if (atr[0] == 0x3F)
    {
      USBH_UsrLog("Inverse convention");
    }
  }

  if (atr_len > 1)
  {
    uint8_t t0 = atr[1];
    uint8_t k = t0 & 0x0F; /* Number of historical bytes */
    USBH_UsrLog("Format byte (T0): 0x%02X", t0);
    USBH_UsrLog("Number of historical bytes: %d", k);
    
    /* Check for interface bytes */
    if ((t0 & 0x10) != 0) USBH_UsrLog("TA1 present");
    if ((t0 & 0x20) != 0) USBH_UsrLog("TB1 present");
    if ((t0 & 0x40) != 0) USBH_UsrLog("TC1 present");
    if ((t0 & 0x80) != 0) USBH_UsrLog("TD1 present");
  }
}

/**
  * @brief  User callback when device connection is detected
  * @param  None
  * @retval None
  */
void USBH_UserProcess(USBH_HandleTypeDef *phost, uint8_t id)
{
  switch (id)
  {
    case HOST_USER_SELECT_CONFIGURATION:
      break;

    case HOST_USER_CONNECTION:
      USBH_UsrLog("USB device connected");
      break;

    case HOST_USER_DISCONNECTION:
      USBH_UsrLog("USB device disconnected");
      break;

    case HOST_USER_CLASS_ACTIVE:
      USBH_UsrLog("USB device class active");
      break;

    case HOST_USER_CLASS_SELECTED:
      USBH_UsrLog("USB device class selected");
      break;

    default:
      break;
  }
}
