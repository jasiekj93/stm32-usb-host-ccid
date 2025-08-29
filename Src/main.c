/**
  ******************************************************************************
  * @file    USB_Host/MSC_Standalone/Src/main.c
  * @author  MCD Application Team
  * @brief   USB host Mass storage demo main file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2016 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Includes ----------------------------------------------------------------- */
#include "main.h"
#include "usbh_ccid.h"
#include <string.h>  /* for memcpy */

/* Private typedef ---------------------------------------------------------- */
typedef enum {
  CARD_STATE_NOT_PRESENT = 0,
  CARD_STATE_PRESENT,
  CARD_STATE_POWERED_ON,
  CARD_STATE_READY,
  CARD_STATE_ERROR
} CardStateTypeDef;

/* Private define ----------------------------------------------------------- */
#define CCID_SLOT_NUM                0     /* Most readers use slot 0 */
#define CCID_VOLTAGE_AUTO            0     /* Auto voltage selection */
#define CCID_VOLTAGE_5V              1     /* 5V power supply */
#define CCID_VOLTAGE_3V              2     /* 3V power supply */
#define CCID_VOLTAGE_1_8V            3     /* 1.8V power supply */

/* Maximum APDU sizes */
#define MAX_APDU_COMMAND_SIZE        255
#define MAX_APDU_RESPONSE_SIZE       256
#define MAX_ATR_SIZE                 32

/* Common APDU commands */
#define SELECT_FILE_CLA              0x00
#define SELECT_FILE_INS              0xA4
#define SELECT_FILE_P1               0x04   /* Select by name */
#define SELECT_FILE_P2               0x00

#define GET_RESPONSE_CLA             0x00
#define GET_RESPONSE_INS             0xC0
#define GET_RESPONSE_P1              0x00
#define GET_RESPONSE_P2              0x00
/* Private define ----------------------------------------------------------- */
/* Private macro ------------------------------------------------------------ */
/* Private variables -------------------------------------------------------- */
USBH_HandleTypeDef hUSBHost;
MSC_ApplicationTypeDef Appli_state = APPLICATION_IDLE;
char USBDISKPath[4];            /* USB Host logical drive path */

/* Smart Card variables */
static CardStateTypeDef Card_State = CARD_STATE_NOT_PRESENT;
static uint8_t Card_ATR[MAX_ATR_SIZE];
static uint8_t Card_ATR_Length = 0;
static uint8_t APDU_Command[MAX_APDU_COMMAND_SIZE];
static uint8_t APDU_Response[MAX_APDU_RESPONSE_SIZE];

/* Private function prototypes ---------------------------------------------- */
static void SystemClock_Config(void);
static void USBH_UserProcess(USBH_HandleTypeDef * phost, uint8_t id);
static void MSC_InitApplication(void);
static void MPU_Config(void);
static void CPU_CACHE_Enable(void);
static void Error_Handler(void);

/* Smart Card function prototypes */
static USBH_StatusTypeDef SmartCard_PowerOn(void);
static USBH_StatusTypeDef SmartCard_PowerOff(void);
static USBH_StatusTypeDef SmartCard_SendAPDU(uint8_t *command, uint16_t cmd_len, 
                                             uint8_t *response, uint16_t *resp_len);
static USBH_StatusTypeDef SmartCard_SelectFile(uint8_t *aid, uint8_t aid_len);
static void SmartCard_DisplayATR(void);
static void SmartCard_TestBasicOperations(void);
static void SmartCard_ProcessMenu(void);
static USBH_StatusTypeDef SmartCard_PowerOnWithRetry(uint8_t voltage);

/* Private functions -------------------------------------------------------- */

/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int main(void)
{
  /* Configure the MPU for SDRAM */
  MPU_Config();

  /* Enable the CPU Cache */
  CPU_CACHE_Enable();

  /* STM32F7xx HAL library initialization: - Configure the Flash ART
   * accelerator on ITCM interface - Configure the Systick to generate an
   * interrupt each 1 msec - Set NVIC Group Priority to 4 - Low Level
   * Initialization */
  HAL_Init();

  /* Configure the System clock to have a frequency of 200 MHz */
  SystemClock_Config();

    /* Initialize USART */
  MX_USART6_UART_Init();

  /* Init MSC Application */
  MSC_InitApplication();

  /* Init Host Library */
  USBH_Init(&hUSBHost, USBH_UserProcess, 0);

  /* Add Supported Class */
  USBH_RegisterClass(&hUSBHost, USBH_MSC_CLASS);   // Re-enable MSC for testing
  USBH_RegisterClass(&hUSBHost, USBH_CCID_CLASS);  // Keep CCID enabled

  /* Start Host Process */
  USBH_Start(&hUSBHost);

  /* Run Application (Blocking mode) */
  while (1)
  {
    /* USB Host Background task */
    USBH_Process(&hUSBHost);

    /* Menu Process - based on active class */
    if (hUSBHost.pActiveClass == USBH_CCID_CLASS)
    {
      /* Smart Card Menu Process - only when CCID is active */
      SmartCard_ProcessMenu();
    }
    else if (hUSBHost.pActiveClass == USBH_MSC_CLASS)
    {
      /* MSC Menu Process - only when MSC is active */
      MSC_MenuProcess();
    }
    /* If no class is active yet, don't process any menu */
    
    /* Debug: Check button state periodically */
    static uint32_t button_debug_counter = 0;
    if (++button_debug_counter >= 1000) /* Every ~2 seconds */
    {
      button_debug_counter = 0;
      
      /* Check if we're in the right state for smart card operations */
      if (hUSBHost.pActiveClass == USBH_CCID_CLASS)
      {
        LCD_UsrLog("CCID active, Appli_state=%d, Button=%d", 
                   Appli_state, BSP_PB_GetState(BUTTON_TAMPER));
      }
    }
    
    /* Debug: Periodically log USB host state for troubleshooting */
    static uint32_t debug_counter = 0;
    static HOST_StateTypeDef last_state = HOST_IDLE;
    static ENUM_StateTypeDef last_enum_state = ENUM_IDLE;
    static CMD_StateTypeDef last_req_state = CMD_SEND;
    
    if (++debug_counter >= 2500)  /* Every ~5 seconds (2ms * 2500) */
    {
      debug_counter = 0;
      
      /* Log state changes */
      if (hUSBHost.gState != last_state || 
          hUSBHost.EnumState != last_enum_state ||
          hUSBHost.RequestState != last_req_state)
      {
        LCD_UsrLog("USB States - Host:%d Enum:%d Req:%d Ctrl:%d\n", 
                   hUSBHost.gState, hUSBHost.EnumState, 
                   hUSBHost.RequestState, hUSBHost.Control.state);
        
        last_state = hUSBHost.gState;
        last_enum_state = hUSBHost.EnumState;
        last_req_state = hUSBHost.RequestState;
        
        /* If stuck in enumeration, show control transfer details */
        if (hUSBHost.gState == HOST_ENUMERATION)
        {
          LCD_UsrLog("Control: timer=%lu, errorcount=%d\n", 
                     hUSBHost.Control.timer, hUSBHost.Control.errorcount);
        }
      }
      
      /* Special case: if states haven't changed for a while, show periodic status */
      static uint32_t stuck_counter = 0;
      if (hUSBHost.gState == HOST_ENUMERATION && hUSBHost.RequestState == CMD_WAIT)
      {
        if (++stuck_counter >= 3)  /* After 15 seconds of no progress */
        {
          stuck_counter = 0;
          LCD_UsrLog("STUCK: Host in enumeration, Req=CMD_WAIT, Ctrl=%d\n", 
                     hUSBHost.Control.state);
          LCD_UsrLog("Timer: %lu, Error count: %d\n", 
                     hUSBHost.Timer, hUSBHost.Control.errorcount);
                     
          /* Force recovery if stuck too long */
          if (hUSBHost.Control.errorcount < 2)  /* USBH_MAX_ERROR_COUNT = 0x02U */
          {
            LCD_UsrLog("Forcing control transfer reset...\n");
            hUSBHost.Control.state = CTRL_ERROR;  /* Force error state to trigger retry */
          }
          else
          {
            LCD_UsrLog("Max errors reached, forcing host restart...\n");
            USBH_Stop(&hUSBHost);
            HAL_Delay(500);
            USBH_Start(&hUSBHost);
          }
        }
      }
      else
      {
        stuck_counter = 0;
      }
    }
    
    /* Add a small delay to prevent overwhelming the system and device */
    HAL_Delay(2);
  }
}

/**
  * @brief  MSC application Init.
  * @param  None
  * @retval None
  */
static void MSC_InitApplication(void)
{
  /* Configure Key Button */
  BSP_PB_Init(BUTTON_TAMPER, BUTTON_MODE_GPIO);

  /* Configure LED1 */
  BSP_LED_Init(LED1);

  /* Initialize the LCD */
  BSP_LCD_Init();

  /* LCD Layer Initialization */
  BSP_LCD_LayerDefaultInit(1, LCD_FB_START_ADDRESS);

  /* Select the LCD Layer */
  BSP_LCD_SelectLayer(1);

  /* Enable the display */
  BSP_LCD_DisplayOn();

  /* Initialize the LCD Log module */
  LCD_LOG_Init();

#ifdef USE_USB_HS
  LCD_LOG_SetHeader((uint8_t *) " USB OTG HS MSC Host");
#else
  LCD_LOG_SetHeader((uint8_t *) " USB OTG FS MSC Host");
#endif

  LCD_UsrLog("USB Host library started.\n");

  /* Initialize menu and MSC process */
  Menu_Init();
}

/**
  * @brief  User Process
  * @param  phost: Host Handle
  * @param  id: Host Library user message ID
  * @retval None
  */
static void USBH_UserProcess(USBH_HandleTypeDef * phost, uint8_t id)
{
  switch (id)
  {
  case HOST_USER_SELECT_CONFIGURATION:
    LCD_UsrLog("Configuration Selected\n");
    break;

  case HOST_USER_DISCONNECTION:
    Appli_state = APPLICATION_DISCONNECT;
    LCD_UsrLog("USB Device Disconnected\n");
    
    /* Add delay before next connection attempt */
    HAL_Delay(200);
    
    if(phost->pActiveClass == USBH_MSC_CLASS)
    {
        if (f_mount(NULL, "", 0) != FR_OK)
        {
        LCD_ErrLog("ERROR : Cannot DeInitialize FatFs! \n");
        }
        if (FATFS_UnLinkDriver(USBDISKPath) != 0)
        {
        LCD_ErrLog("ERROR : Cannot UnLink FatFS Driver! \n");
        }
    }
    break;

  case HOST_USER_CLASS_ACTIVE:
    LCD_UsrLog("HOST_USER_CLASS_ACTIVE event received");
    
    /* Check which class is active */
    if (phost->pActiveClass == USBH_MSC_CLASS)
    {
      LCD_UsrLog("MSC Class Active - Mass Storage Device\n");
      Appli_state = APPLICATION_READY;
    }
    else if (phost->pActiveClass == USBH_CCID_CLASS)
    {
      LCD_UsrLog("CCID Class Active - Smart Card Reader\n");
      Appli_state = APPLICATION_READY;
      
      /* Initialize smart card state */
      Card_State = CARD_STATE_PRESENT;
      Card_ATR_Length = 0;
      
      LCD_UsrLog("===== SMART CARD READER READY =====");
      LCD_UsrLog("Press TAMPER button to:");
      LCD_UsrLog("- Power on card (when present)");
      LCD_UsrLog("- Run basic tests (when powered)");
      LCD_UsrLog("- Recover card (on error)");
      LCD_UsrLog("===================================");
    }
    else
    {
      LCD_UsrLog("Unknown Class Active: %p\n", phost->pActiveClass);
      Appli_state = APPLICATION_READY;
    }
    
    LCD_UsrLog("Appli_state set to: %d", Appli_state);
    break;

  case HOST_USER_CONNECTION:
    LCD_UsrLog("USB Device Connected - Detecting Class...\n");
    
    /* Add longer delay to let device fully stabilize */
    HAL_Delay(500);
    
    /* Print device information for debugging */
    if (phost->device.DevDesc.idVendor != 0)
    {
      LCD_UsrLog("VID: %04Xh, PID: %04Xh\n", 
                 phost->device.DevDesc.idVendor, 
                 phost->device.DevDesc.idProduct);
      LCD_UsrLog("Device Class: %02Xh, SubClass: %02Xh\n",
                 phost->device.DevDesc.bDeviceClass,
                 phost->device.DevDesc.bDeviceSubClass);
      LCD_UsrLog("Max Packet Size: %d\n", phost->device.DevDesc.bMaxPacketSize);
    }
    
    /* Only initialize FatFS for MSC devices */
    /* We'll check the class after enumeration is complete */
    break;

  case HOST_USER_CLASS_SELECTED:
    LCD_UsrLog("USB Device Class Selected\n");
    
    /* Initialize FatFS only for MSC class */
    if (phost->pActiveClass == USBH_MSC_CLASS)
    {
      LCD_UsrLog("Initializing FatFS for MSC device...\n");
      if (FATFS_LinkDriver(&USBH_Driver, USBDISKPath) == 0)
      {
        if (f_mount(&USBH_fatfs, "", 0) != FR_OK)
        {
          LCD_ErrLog("ERROR : Cannot Initialize FatFs! \n");
        }
        else
        {
          LCD_UsrLog("FatFS initialized successfully\n");
        }
      }
    }
    else if (phost->pActiveClass == USBH_CCID_CLASS)
    {
      LCD_UsrLog("CCID device ready for smart card operations\n");
      
      /* For CCID, we can set the application state here since some implementations
         might not send HOST_USER_CLASS_ACTIVE */
      if (Appli_state != APPLICATION_READY)
      {
        LCD_UsrLog("Setting CCID application ready state");
        Appli_state = APPLICATION_READY;
        Card_State = CARD_STATE_PRESENT;
        Card_ATR_Length = 0;
        
        LCD_UsrLog("===== SMART CARD READER READY =====");
        LCD_UsrLog("Press TAMPER button to:");
        LCD_UsrLog("- Power on card (when present)");
        LCD_UsrLog("- Run basic tests (when powered)");
        LCD_UsrLog("- Recover card (on error)");
        LCD_UsrLog("===================================");
      }
    }
    else
    {
      LCD_UsrLog("Unknown device class: %p", phost->pActiveClass);
    }
    break;

  case HOST_USER_UNRECOVERED_ERROR:
    LCD_ErrLog("UNRECOVERED ERROR: USB Host operation failed\n");
    LCD_UsrLog("Attempting to recover...\n");
    
    /* Try to recover by restarting the USB host */
    HAL_Delay(1000);
    USBH_Stop(phost);
    HAL_Delay(500);
    USBH_Start(phost);
    break;

  default:
    LCD_UsrLog("Unknown User Process ID: %d\n", id);
    break;
  }
}

/**
  * @brief This function provides accurate delay (in milliseconds) based
  *        on SysTick counter flag.
  * @note This function is declared as __weak to be overwritten in case of other
  *       implementations in user file.
  * @param Delay: specifies the delay time length, in milliseconds.
  * @retval None
  */

void HAL_Delay(__IO uint32_t Delay)
{
  while (Delay)
  {
    if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)
    {
      Delay--;
    }
  }
}

/**
  * @brief  Toggles LEDs to show user input state.
  * @param  None
  * @retval None
  */
void Toggle_Leds(void)
{
  static uint32_t ticks;

  if (ticks++ == 100)
  {
    BSP_LED_Toggle(LED1);
    ticks = 0;
  }
}

/**
  * @brief  System Clock Configuration
  *         The system Clock is configured as follow :
  *            System Clock source            = PLL (HSE)
  *            SYSCLK(Hz)                     = 200000000
  *            HCLK(Hz)                       = 200000000
  *            AHB Prescaler                  = 1
  *            APB1 Prescaler                 = 4
  *            APB2 Prescaler                 = 2
  *            HSE Frequency(Hz)              = 25000000
  *            PLL_M                          = 25
  *            PLL_N                          = 400
  *            PLL_P                          = 2
  *            PLLSAI_N                       = 384
  *            PLLSAI_P                       = 8
  *            VDD(V)                         = 3.3
  *            Main regulator output voltage  = Scale1 mode
  *            Flash Latency(WS)              = 7
  * @param  None
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_ClkInitTypeDef RCC_ClkInitStruct;
  RCC_OscInitTypeDef RCC_OscInitStruct;
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct;

  /* Enable HSE Oscillator and activate PLL with HSE as source */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSIState = RCC_HSI_OFF;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 400;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 8;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /* Activate the OverDrive to reach the 200 Mhz Frequency */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
  {
    Error_Handler();
  }

  /* Select PLLSAI output as USB clock source */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_CLK48;
  PeriphClkInitStruct.Clk48ClockSelection = RCC_CLK48SOURCE_PLLSAIP;
  PeriphClkInitStruct.PLLSAI.PLLSAIN = 192;
  PeriphClkInitStruct.PLLSAI.PLLSAIQ = 4;
  PeriphClkInitStruct.PLLSAI.PLLSAIP = RCC_PLLSAIP_DIV4;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /* Select PLL as system clock source and configure the HCLK, PCLK1 and PCLK2
   * clocks dividers */
  RCC_ClkInitStruct.ClockType = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                 RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2);
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_6) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  Configure the MPU attributes as Write Through For SDRAM.
  * @note   The Base Address is 0xC0000000.
  *         The Region Size is 8MB, it is related to SDRAM memory size.
  * @param  None
  * @retval None
  */
static void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct;
  
  /* Disable the MPU */
  HAL_MPU_Disable();
  
  /* Configure the MPU as Strongly ordered for not defined regions */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.BaseAddress = 0x00;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* Configure the MPU attributes for SDRAM as WT */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.BaseAddress = SDRAM_DEVICE_ADDR;
  MPU_InitStruct.Size = MPU_REGION_SIZE_8MB;
  MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_CACHEABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER1;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.SubRegionDisable = 0x00;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* Configure the MPU attributes FMC control registers */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.BaseAddress = 0xA0000000;
  MPU_InitStruct.Size = MPU_REGION_SIZE_8KB;
  MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_BUFFERABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER2;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.SubRegionDisable = 0x0;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  
  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* Enable the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}


/**
  * @brief  This function is executed in case of error occurrence.
  * @param  None
  * @retval None
  */
static void Error_Handler(void)
{
  /* User may add here some code to deal with this error */
  while (1)
  {
  }
}

/**
  * @brief  CPU L1-Cache enable.
  * @param  None
  * @retval None
  */
static void CPU_CACHE_Enable(void)
{
  /* Enable I-Cache */
  SCB_EnableICache();

  /* Enable D-Cache */
  SCB_EnableDCache();
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t * file, uint32_t line)
{
  /* User can add his own implementation to report the file name and line
   * number, ex: printf("Wrong parameters value: file %s on line %d\r\n", file,
   * line) */

  /* Infinite loop */
  while (1)
  {
  }
}
#endif

/**
  * @brief  Power on the smart card
  * @param  None
  * @retval USBH_StatusTypeDef
  */
static USBH_StatusTypeDef SmartCard_PowerOn(void)
{
  USBH_StatusTypeDef status;
  
  LCD_UsrLog("Powering on smart card...");
  
  /* Check if CCID class is properly initialized */
  if (hUSBHost.pActiveClass != USBH_CCID_CLASS)
  {
    LCD_ErrLog("CCID class not active!");
    return USBH_FAIL;
  }
  
  /* Check if CCID class data is available */
  if (hUSBHost.pActiveClass->pData == NULL)
  {
    LCD_ErrLog("CCID class data not initialized!");
    return USBH_FAIL;
  }
  
  LCD_UsrLog("CCID class is active and data is initialized");
  
  /* First check if a card is present */
  uint8_t slot_status = USBH_CCID_GetSlotStatus(&hUSBHost, CCID_SLOT_NUM);
  LCD_UsrLog("Slot status before power on: 0x%02X", slot_status);
  
  /* Common slot status values:
   * 0x00 = ICC present and active
   * 0x01 = ICC present and inactive
   * 0x02 = No ICC present
   */
  if (slot_status == 0x02)
  {
    LCD_ErrLog("No smart card detected in slot!");
    Card_State = CARD_STATE_NOT_PRESENT;
    return USBH_FAIL;
  }
  
  /* Try auto voltage first, then 3V, then 5V if it fails */
  LCD_UsrLog("Trying auto voltage...");
  status = SmartCard_PowerOnWithRetry(CCID_VOLTAGE_AUTO);
  
  if (status != USBH_OK)
  {
    LCD_UsrLog("Auto voltage failed, trying 3V...");
    status = SmartCard_PowerOnWithRetry(CCID_VOLTAGE_3V);
    
    if (status != USBH_OK)
    {
      LCD_UsrLog("3V power failed, trying 5V...");
      status = SmartCard_PowerOnWithRetry(CCID_VOLTAGE_5V);
    }
  }
  
  if (status == USBH_OK)
  {
    Card_State = CARD_STATE_POWERED_ON;
    LCD_UsrLog("Smart card powered on successfully!");
    SmartCard_DisplayATR();
  }
  else
  {
    LCD_ErrLog("Failed to power on smart card! Status: %d", status);
    Card_State = CARD_STATE_ERROR;
    
    /* Additional debugging */
    uint8_t final_slot_status = USBH_CCID_GetSlotStatus(&hUSBHost, CCID_SLOT_NUM);
    LCD_UsrLog("Final slot status: 0x%02X", final_slot_status);
  }
  
  return status;
}

/**
  * @brief  Power off the smart card
  * @param  None
  * @retval USBH_StatusTypeDef
  */
static USBH_StatusTypeDef SmartCard_PowerOff(void)
{
  USBH_StatusTypeDef status;
  
  LCD_UsrLog("Powering off smart card...");
  
  /* Check slot status before power off */
  uint8_t slot_status = USBH_CCID_GetSlotStatus(&hUSBHost, CCID_SLOT_NUM);
  LCD_UsrLog("Slot status before power off: 0x%02X", slot_status);
  
  status = USBH_CCID_IccPowerOff(&hUSBHost, CCID_SLOT_NUM);
  
  LCD_UsrLog("Power off attempt: status=%d", status);
  
  if (status == USBH_OK)
  {
    Card_State = CARD_STATE_PRESENT;
    Card_ATR_Length = 0;
    LCD_UsrLog("Smart card powered off successfully!");
    
    /* Check final slot status */
    uint8_t final_slot_status = USBH_CCID_GetSlotStatus(&hUSBHost, CCID_SLOT_NUM);
    LCD_UsrLog("Final slot status: 0x%02X", final_slot_status);
  }
  else
  {
    LCD_ErrLog("Failed to power off smart card! Status: %d", status);
  }
  
  return status;
}

/**
  * @brief  Send APDU command to smart card
  * @param  command: APDU command buffer
  * @param  cmd_len: Command length
  * @param  response: Response buffer
  * @param  resp_len: Pointer to response length
  * @retval USBH_StatusTypeDef
  */
static USBH_StatusTypeDef SmartCard_SendAPDU(uint8_t *command, uint16_t cmd_len, 
                                             uint8_t *response, uint16_t *resp_len)
{
  USBH_StatusTypeDef status;
  
  if (Card_State != CARD_STATE_POWERED_ON && Card_State != CARD_STATE_READY)
  {
    LCD_ErrLog("Smart card not powered on!");
    return USBH_FAIL;
  }
  
  LCD_UsrLog("Sending APDU command (%d bytes)...", cmd_len);
  
  /* Print command for debugging */
  LCD_UsrLog("CMD: ");
  for (int i = 0; i < cmd_len && i < 16; i++)
  {
    LCD_UsrLog("%02X ", command[i]);
  }
  if (cmd_len > 16) LCD_UsrLog("...");
  LCD_UsrLog("");
  
  status = USBH_CCID_XfrBlock(&hUSBHost, CCID_SLOT_NUM, command, cmd_len,
                              response, resp_len, 5000); /* 5 second timeout */
  
  if (status == USBH_OK)
  {
    LCD_UsrLog("APDU response received (%d bytes)", *resp_len);
    
    /* Print response for debugging */
    LCD_UsrLog("RSP: ");
    for (int i = 0; i < *resp_len && i < 16; i++)
    {
      LCD_UsrLog("%02X ", response[i]);
    }
    if (*resp_len > 16) LCD_UsrLog("...");
    
    /* Check SW1 SW2 status words */
    if (*resp_len >= 2)
    {
      uint8_t sw1 = response[*resp_len - 2];
      uint8_t sw2 = response[*resp_len - 1];
      LCD_UsrLog("Status: %02X%02X", sw1, sw2);
      
      if (sw1 == 0x90 && sw2 == 0x00)
      {
        LCD_UsrLog("Command successful!");
        Card_State = CARD_STATE_READY;
      }
      else if (sw1 == 0x61)
      {
        LCD_UsrLog("More data available (%02X bytes)", sw2);
      }
      else if (sw1 == 0x6C)
      {
        LCD_UsrLog("Wrong length, correct length: %02X", sw2);
      }
      else
      {
        LCD_UsrLog("Command failed or warning");
      }
    }
  }
  else
  {
    LCD_ErrLog("APDU command failed!");
  }
  
  return status;
}

/**
  * @brief  Select file/application by AID
  * @param  aid: Application Identifier
  * @param  aid_len: AID length
  * @retval USBH_StatusTypeDef
  */
static USBH_StatusTypeDef SmartCard_SelectFile(uint8_t *aid, uint8_t aid_len)
{
  uint16_t resp_len = MAX_APDU_RESPONSE_SIZE;
  
  /* Build SELECT FILE APDU */
  APDU_Command[0] = SELECT_FILE_CLA;     /* CLA */
  APDU_Command[1] = SELECT_FILE_INS;     /* INS */
  APDU_Command[2] = SELECT_FILE_P1;      /* P1 */
  APDU_Command[3] = SELECT_FILE_P2;      /* P2 */
  APDU_Command[4] = aid_len;             /* Lc */
  
  /* Copy AID */
  memcpy(&APDU_Command[5], aid, aid_len);
  
  /* Le = 0 (expect any length response) */
  APDU_Command[5 + aid_len] = 0x00;
  
  return SmartCard_SendAPDU(APDU_Command, 6 + aid_len, APDU_Response, &resp_len);
}

/**
  * @brief  Display ATR (Answer To Reset) information
  * @param  None
  * @retval None
  */
static void SmartCard_DisplayATR(void)
{
  LCD_UsrLog("ATR (%d bytes):", Card_ATR_Length);
  for (int i = 0; i < Card_ATR_Length; i++)
  {
    LCD_UsrLog("%02X ", Card_ATR[i]);
    if ((i + 1) % 16 == 0) LCD_UsrLog("");
  }
  if (Card_ATR_Length % 16 != 0) LCD_UsrLog("");
}

/**
  * @brief  Test basic smart card operations
  * @param  None
  * @retval None
  */
static void SmartCard_TestBasicOperations(void)
{
  uint8_t test_aid[] = {0xA0, 0x00, 0x00, 0x00, 0x62, 0x03, 0x01, 0x0C, 0x06, 0x01}; /* Example AID */
  
  LCD_UsrLog("=== Smart Card Basic Test ===");
  
  /* Check slot status */
  uint8_t slot_status = USBH_CCID_GetSlotStatus(&hUSBHost, CCID_SLOT_NUM);
  LCD_UsrLog("Slot status: 0x%02X", slot_status);
  
  /* Power on card if not already powered */
  if (Card_State != CARD_STATE_POWERED_ON && Card_State != CARD_STATE_READY)
  {
    if (SmartCard_PowerOn() != USBH_OK)
    {
      LCD_ErrLog("Power on failed!");
      return;
    }
  }
  
  /* Try to select a test application */
  LCD_UsrLog("Attempting to select test application...");
  USBH_StatusTypeDef status = SmartCard_SelectFile(test_aid, sizeof(test_aid));
  
  if (status == USBH_OK)
  {
    LCD_UsrLog("Application selection successful!");
  }
  else
  {
    LCD_UsrLog("Application selection failed (expected for most cards)");
  }
  
  /* Get card parameters */
  uint8_t protocol_data[32];
  status = USBH_CCID_GetParameters(&hUSBHost, CCID_SLOT_NUM, protocol_data);
  if (status == USBH_OK)
  {
    LCD_UsrLog("Card parameters retrieved successfully");
  }
  
  LCD_UsrLog("=== Test Complete ===");
}

/**
  * @brief  Process smart card menu based on button press
  * @param  None
  * @retval None
  */
static void SmartCard_ProcessMenu(void)
{
  static uint32_t button_counter = 0;
  static uint32_t last_button_state = GPIO_PIN_RESET;
  
  /* Check button state every 100ms */
  if (++button_counter >= 50) /* 50 * 2ms = 100ms */
  {
    button_counter = 0;
    
    uint32_t current_button_state = BSP_PB_GetState(BUTTON_TAMPER);
    
    /* Debug: Log button state changes */
    if (current_button_state != last_button_state)
    {
      LCD_UsrLog("Button state changed: %d -> %d", last_button_state, current_button_state);
      last_button_state = current_button_state;
    }
    
    /* Check tamper button for smart card operations */
    /* Try both active high and active low logic */
    if (current_button_state == GPIO_PIN_SET || current_button_state == GPIO_PIN_RESET)
    {
      /* Only process on button press (transition) */
      static uint8_t button_pressed = 0;
      
      if (current_button_state == GPIO_PIN_SET && !button_pressed)
      {
        button_pressed = 1;
        LCD_UsrLog("Button pressed (active high)! Processing...");
      }
      else if (current_button_state == GPIO_PIN_RESET && button_pressed)
      {
        button_pressed = 0;
        LCD_UsrLog("Button released (was active high)");
        return; /* Don't process on release */
      }
      else if (current_button_state == GPIO_PIN_RESET && last_button_state == GPIO_PIN_SET)
      {
        LCD_UsrLog("Button pressed (active low)! Processing...");
      }
      else
      {
        return; /* No button press detected */
      }
      
      /* Debounce delay */
      HAL_Delay(200);
      
      /* Check if CCID is ready */
      if (!USBH_CCID_IsReady(&hUSBHost))
      {
        LCD_UsrLog("CCID reader not ready");
        return;
      }
      
      LCD_UsrLog("CCID ready, card state: %d", Card_State);
      
      /* Perform different operations based on current card state */
      switch (Card_State)
      {
        case CARD_STATE_NOT_PRESENT:
        case CARD_STATE_PRESENT:
          /* Try to power on the card */
          SmartCard_PowerOn();
          break;
          
        case CARD_STATE_POWERED_ON:
        case CARD_STATE_READY:
          /* Run basic test operations */
          SmartCard_TestBasicOperations();
          break;
          
        case CARD_STATE_ERROR:
          /* Try to recover by powering off then on */
          LCD_UsrLog("Attempting card recovery...");
          SmartCard_PowerOff();
          HAL_Delay(500);
          SmartCard_PowerOn();
          break;
          
        default:
          LCD_UsrLog("Unknown card state: %d", Card_State);
          break;
      }
    }
  }
}

/**
  * @brief  Power on smart card with polling until completion
  * @param  voltage: Voltage level to use
  * @retval USBH_StatusTypeDef
  */
static USBH_StatusTypeDef SmartCard_PowerOnWithRetry(uint8_t voltage)
{
  USBH_StatusTypeDef status;
  uint32_t timeout = 0;
  const uint32_t max_timeout = 50; /* 50 * 100ms = 5 seconds */
  
  LCD_UsrLog("PowerOn attempt with voltage %d...", voltage);
  
  Card_ATR_Length = MAX_ATR_SIZE;
  
  /* Keep calling the power on function until it's no longer busy */
  do {
    status = USBH_CCID_IccPowerOn(&hUSBHost, CCID_SLOT_NUM, voltage, 
                                  Card_ATR, &Card_ATR_Length);
    
    if (status == USBH_BUSY)
    {
      /* Process USB host to allow transfers to complete */
      USBH_Process(&hUSBHost);
      HAL_Delay(100);
      timeout++;
      
      if (timeout % 10 == 0) /* Log every second */
      {
        LCD_UsrLog("Still busy... (%d/5 sec)", timeout/10);
      }
    }
  } while (status == USBH_BUSY && timeout < max_timeout);
  
  if (timeout >= max_timeout)
  {
    LCD_ErrLog("PowerOn timeout after 5 seconds");
    return USBH_FAIL;
  }
  
  LCD_UsrLog("PowerOn completed: status=%d (0=OK, 1=FAIL, 2=BUSY, 3=NOT_SUPPORTED)", status);
  return status;
}

