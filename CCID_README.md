# CCID USB Host Implementation

This implementation provides a complete USB Host CCID (Chip Card Interface Device) class driver based on the existing MSC (Mass Storage Class) implementation in the STM32 USB Host Library.

## Overview

The CCID implementation follows the "Universal Serial Bus Device Class: Smart Card CCID Specification Rev 1.1" and provides support for smart card readers that use the CCID protocol.

## Features

- Complete CCID host implementation compatible with STM32 USB Host Library
- Support for all standard CCID commands:
  - ICC Power On/Off
  - Get Slot Status
  - XFR Block (APDU exchange)
  - Get/Set Parameters
  - Escape commands
- Class-specific requests (Get Data Rates, Get Clock Frequencies, Abort)
- Multi-slot support (up to 16 slots)
- Interrupt endpoint support for slot status changes
- Error handling and timeout management

## Files Structure

```
Middlewares/ST/STM32_USB_Host_Library/Class/CCID/
├── Inc/
│   └── usbh_ccid.h          # CCID class header file
└── Src/
    └── usbh_ccid.c          # CCID class implementation

Src/
└── ccid_example.c           # Usage example
```

## Integration

### 1. Include the CCID class in your project

Add the CCID files to your project and include the header:

```c
#include "usbh_ccid.h"
```

### 2. Register the CCID class

```c
USBH_HandleTypeDef hUsbHostFS;

/* Initialize USB Host */
USBH_Init(&hUsbHostFS, USBH_UserProcess, 0);

/* Register CCID class */
USBH_RegisterClass(&hUsbHostFS, USBH_CCID_CLASS);

/* Start USB Host */
USBH_Start(&hUsbHostFS);
```

### 3. Use CCID functions in your application

```c
/* Check if CCID device is ready */
if (USBH_CCID_IsReady(&hUsbHostFS) == 1)
{
    uint8_t atr[32];
    uint8_t atr_len = sizeof(atr);
    
    /* Power on ICC and get ATR */
    if (USBH_CCID_IccPowerOn(&hUsbHostFS, 0, 0, atr, &atr_len) == USBH_OK)
    {
        /* ICC powered on successfully */
        /* Send APDU commands using USBH_CCID_XfrBlock() */
        
        uint8_t command[] = {0x00, 0xA4, 0x04, 0x00, 0x00}; /* SELECT */
        uint8_t response[256];
        uint16_t response_len = sizeof(response);
        
        if (USBH_CCID_XfrBlock(&hUsbHostFS, 0, command, sizeof(command),
                               response, &response_len, 1000) == USBH_OK)
        {
            /* Process response */
        }
        
        /* Power off ICC when done */
        USBH_CCID_IccPowerOff(&hUsbHostFS, 0);
    }
}
```

## API Reference

### Core Functions

- `USBH_CCID_IsReady()` - Check if CCID device is ready
- `USBH_CCID_GetSlotStatus()` - Get current slot status

### ICC Control Functions

- `USBH_CCID_IccPowerOn()` - Power on ICC and retrieve ATR
- `USBH_CCID_IccPowerOff()` - Power off ICC

### Communication Functions

- `USBH_CCID_XfrBlock()` - Exchange APDU with smart card
- `USBH_CCID_GetParameters()` - Get current protocol parameters
- `USBH_CCID_SetParameters()` - Set protocol parameters
- `USBH_CCID_Escape()` - Send escape command

### Class-Specific Requests

- `USBH_CCID_GetDataRates()` - Get supported data rates
- `USBH_CCID_GetClockFrequencies()` - Get supported clock frequencies
- `USBH_CCID_Abort()` - Abort current command

## Constants and Definitions

### CCID Class Codes
- `USB_CCID_CLASS` (0x0B) - CCID device class
- `CCID_SUB_CLASS` (0x00) - CCID sub-class
- `CCID_PROTOCOL` (0x00) - CCID protocol

### Command Codes
- `PC_TO_RDR_ICCPOWERON` (0x62) - Power on ICC
- `PC_TO_RDR_ICCPOWEROFF` (0x63) - Power off ICC
- `PC_TO_RDR_GETSLOTSTATUS` (0x65) - Get slot status
- `PC_TO_RDR_XFRBLOCK` (0x6F) - Exchange block
- `PC_TO_RDR_GETPARAMETERS` (0x6C) - Get parameters
- `PC_TO_RDR_SETPARAMETERS` (0x61) - Set parameters
- `PC_TO_RDR_ESCAPE` (0x6B) - Escape command

### Response Codes
- `RDR_TO_PC_DATABLOCK` (0x80) - Data block response
- `RDR_TO_PC_SLOTSTATUS` (0x81) - Slot status response
- `RDR_TO_PC_PARAMETERS` (0x82) - Parameters response
- `RDR_TO_PC_ESCAPE` (0x83) - Escape response

### Slot Status
- `CCID_SLOT_STATUS_ICC_PRESENT_ACTIVE` (0x00) - ICC present and active
- `CCID_SLOT_STATUS_ICC_PRESENT_INACTIVE` (0x01) - ICC present but inactive
- `CCID_SLOT_STATUS_ICC_NOT_PRESENT` (0x02) - No ICC present

## Protocol Support

The implementation supports both T=0 and T=1 protocols:

### T=0 Protocol
- Character-oriented transmission
- Single byte transmission
- Procedure bytes for flow control

### T=1 Protocol
- Block-oriented transmission
- Error detection and correction
- Sequence numbering

## Error Handling

The implementation includes comprehensive error handling:

- Command timeout detection
- Invalid response handling
- Slot error reporting
- Communication error recovery

## Example Usage

See `ccid_example.c` for a complete working example that demonstrates:

1. Device connection detection
2. ICC power on and ATR retrieval
3. APDU command exchange
4. Parameter retrieval
5. ICC power off

## Compatibility

This implementation is compatible with:

- STM32F7xx series microcontrollers
- STM32 USB Host Library
- CCID specification v1.1
- Standard smart card readers supporting CCID protocol

## Notes

- Maximum message size is 271 bytes (including 10-byte header)
- Supports up to 16 slots per device
- Interrupt endpoint support for slot change notifications
- Sequence number management for command tracking
- Automatic voltage level detection during ICC power on

## Dependencies

- STM32 HAL Library
- STM32 USB Host Library
- Standard C library functions (memcpy, memset)

## License

Copyright (c) 2015 STMicroelectronics.
All rights reserved.

This software is licensed under terms that can be found in the LICENSE file
in the root directory of this software component.
If no LICENSE file comes with this software, it is provided AS-IS.
