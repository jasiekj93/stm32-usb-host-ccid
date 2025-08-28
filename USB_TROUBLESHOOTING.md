# USB Host CCID Troubleshooting Guide

## Current Issue Analysis

Based on the debug output you provided:
```
USB Host library started.
Starting MSC Demo
USB Device Connected
USB Device Reset Completed
PID: 3437h
VID: 8e6h
Address (#1) assigned.
ERROR: Control error: Get Device configuration descriptor request failed
USB Device Connected
USB Device disconnected
```

## Device Information
- **VID**: 08E6h (Unknown vendor, possibly a smart card reader)
- **PID**: 3437h
- **Error**: Configuration descriptor request failed

## Potential Causes and Solutions

### 1. Timing Issues
The device might need more time between reset and descriptor requests.

**Solution**: Add delays in the USB host stack or increase timeout values.

### 2. Buffer Size Issues
The configuration descriptor might be larger than the allocated buffer.

**Solution**: We've already increased the buffer sizes in `usbh_conf.h`:
- `USBH_MAX_SIZE_CONFIGURATION` from 0x200 to 0x400
- `USBH_MAX_DATA_BUFFER` from 0x200 to 0x400

### 3. Power Supply Issues
Smart card readers often require more power than simple USB devices.

**Solution**: 
- Ensure adequate power supply to the USB port
- Check if the device requires external power
- Verify USB cable quality

### 4. Device-Specific Compatibility
Some smart card readers have non-standard implementations.

**Solution**: 
- Check if this specific device (VID:08E6, PID:3437) is known to work with other systems
- Look for device-specific drivers or documentation

### 5. USB Host Stack Configuration
Multiple class registration might cause conflicts.

**Solution**: Test with only one class at a time:

```c
/* Test with MSC only first */
USBH_RegisterClass(&hUSBHost, USBH_MSC_CLASS);
// USBH_RegisterClass(&hUSBHost, USBH_CCID_CLASS);  // Comment out temporarily
```

Then test with CCID only:
```c
// USBH_RegisterClass(&hUSBHost, USBH_MSC_CLASS);   // Comment out temporarily  
USBH_RegisterClass(&hUSBHost, USBH_CCID_CLASS);
```

## Debugging Steps

### Step 1: Test with Known Good Device
Try with a known working USB mass storage device first to ensure the basic USB host functionality works.

### Step 2: Check USB Host Low-Level Driver
Verify that the USB host controller is properly initialized and working.

### Step 3: Increase Debug Level
The debug level is already set to 2 in `usbh_conf.h`. Monitor the debug output for more detailed information.

### Step 4: Check USB Timing
Some devices require specific timing. You can try adding delays:

```c
/* In USBH_UserProcess function, add delay after connection */
case HOST_USER_CONNECTION:
    LCD_UsrLog("USB Device Connected - Waiting...\n");
    HAL_Delay(500);  // Give device time to stabilize
    // ... rest of connection handling
    break;
```

### Step 5: Verify Hardware Connections
- Check USB cable and connections
- Verify power supply voltage and current capability
- Test with different USB ports if available

## Alternative Testing Approach

### Test Individual Classes

#### For MSC Testing:
```c
/* In main() */
USBH_RegisterClass(&hUSBHost, USBH_MSC_CLASS);
// Don't register CCID class initially
```

#### For CCID Testing:
```c
/* In main() */
USBH_RegisterClass(&hUSBHost, USBH_CCID_CLASS);
// Don't register MSC class initially
```

### Monitor USB Traffic
If possible, use a USB analyzer or oscilloscope to monitor the USB communication and identify where exactly the communication fails.

## Common Smart Card Reader Issues

1. **Non-standard descriptors**: Some readers don't follow the USB specification exactly
2. **Timing sensitivity**: Smart card readers can be more timing-sensitive than mass storage devices
3. **Power requirements**: May need more power or specific power sequencing
4. **Firmware dependencies**: Some readers require specific initialization sequences

## Recommended Next Steps

1. **Test with MSC only** first to isolate the issue
2. **Try a different smart card reader** if available
3. **Check device documentation** for any special requirements
4. **Test with a known working USB device** (like a USB flash drive)
5. **Monitor power consumption** during device connection

## Device Database
The VID:08E6 is not in the common USB vendor database, which suggests:
- It might be a clone or rebrand of another device
- It could have non-standard implementations
- May require specific driver quirks

## Expected Behavior with Working Device

With a properly working device, you should see:
```
USB Host library started.
Starting MSC Demo  
USB Device Connected
USB Device Reset Completed
PID: XXXXh
VID: XXXXh
Address (#1) assigned.
USB Device Connected - Detecting Class...
VID: XXXXh, PID: XXXXh
USB Device Class Selected
[MSC Class Active - Mass Storage Device] OR [CCID Class Active - Smart Card Reader]
```

## Code Changes Made

1. **Enhanced user process function** with better debugging and class detection
2. **Increased buffer sizes** for larger configuration descriptors
3. **Added device type detection** and appropriate initialization
4. **Improved error reporting** and status messages

These changes should provide better debugging information and improve compatibility with various devices.
