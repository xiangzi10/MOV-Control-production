// This file was needed to check the status of the USB power pin for EA testing.

#include <stdint.h>
#include <stm32f2xx.h>
#include "LovBoard.h"
#include "USBPower_public.h"

//	This code uses PortA,b8 for the VBUS (renamed at HP as USB POWER SWITCH) 
// The power switch used is a STMPS2141STR which has an active low enable.

int GetUSBPortPowerSetting( void )
{
	if (GPIOA->ODR & GPIO_ODR_ODR_8) return USB_PORT_OFF; // Pin high is off.
	else return USB_PORT_ON;
}
