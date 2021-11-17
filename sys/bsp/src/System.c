/*
//  System.c                            (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Comp8000 Control - ARM - BSP
//  Author:    Harold Ritter & Craig Vagedes, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  Contains the functions for hardware initialization during boot up and for
//  halting hardware processes and interrupts in preparation for a software
//  reboot to the application.
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.08.31: Started
//
//
// ***************************************************************************
*/

// IAR Tools library includes
//#include <stdio.h>
//#include <stdint.h>
//#include <stdlib.h>
//#include <math.h>
//#include <string.h>


// CMSIS includes
#include <stm32f2xx.h>

#include "MyDefs.h"

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
//#include <queue.h>
#include <semphr.h>


// application includes
#include "LovBoard.h"
#include "System.h"
#include "GPTimer2.h"
//#include "GPTimer3.h"
#include "GPTimer4.h"
#include "Flash.h"
#include "Dac.h"
#include "Gpio.h"
#include "RTC.h"
#include "SPI1.h"
#include "SPI2.h"
//#include "Usart3.h"
//#include "Usart6.h"
#include "BackupDomain.h"
#include "ADC.h"

#include "BackupDomain_public.h"
#include "KeyInput.h"
#include "DeafSupport_public.h"
#include "CRC_public.h"
#include "SafetyCircuit_public.h"
#include "Misc.h"
// Module function prototypes
//
void SystemHardwareInits(void);
void SoftwareInits(void);     // all system software and global var inits
void HardwareInits(void);     // all system hardware inits
//void CreateAppTasksSemsQueues(void);
//uint16_t SetDisplayRefreshRate(uint16_t); // sets the display's refresh rate
void HardwareShutDown(void);  // prep the system for a power-on rebooot
void ExitApp(void);    // reboots the system with the boot loader
// void GetMONpointers(MON, xSemaphoreHandle *);

//extern void target_init(void);// in CMSIS/system_stm32f20x.c


// Module variables
//
p_v_Func_v BootToApp;
uint32_t AppAddress;

// >>> Removed USARTS for now.  Dedicated USART6 as RS232 port.
//void (*MONinitUsart)(void);
//uint8_t (*MONputChar)(char);
//void (*MONputString)(char *);
//uint16_t (*MONgetChar)(void);
//void (*MONgetString)(char *);

//uint8_t *MON_Tx_active;
// xSemaphoreHandle *CntSem_CharReceived;



void SystemHardwareInits(void)
/*
// Perform all hardware and software global variable initializations. BSP
// tasks are also created.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  SoftwareInits();              // initialize software, globals & pointers
  HardwareInits();              // initialize peripheral hardware modules
  //CreateAppTasksSemsQueues();   // create all RTOS objects
}



void SoftwareInits(void)
/*
// Perform all software and global variable initializations.
//
//
// Receives:  void
//
// Returns:   void
*/
{
	// Harold initialized the Bootloader display with zeros and called the dot matrix power up routine here.

	// Code is currently using DebugMon = 6.
/*	
#if DebugMon == 3
  MONinitUsart = Usart3AsynchInit;
  MONputChar = US3PutChar;
  MONputString = US3PutString;
  MONgetChar = US3GetChar;
  MONgetString = US3GetString;
  MON_Tx_active = &Tx3_active;
#endif    // DebugMon == 3

// >>> This port is now dedicated to RS232.  cjv.
#if DebugMon == 6
  MONinitUsart = Usart6AsynchInit;
  MONputChar = US6PutChar;
  MONputString = US6PutString;
  MONgetChar = US6GetChar;
  MONgetString = US6GetString;
  MON_Tx_active = &Tx6_active;
#endif    // DebugMon == 6
*/
}


void HardwareInits(void)
/*
// Perform all hardware initialization on and off the microcontroller.
//
//
// Receives:  void
//
// Returns:   void
*/
{
	// Enable the clock to the power and backup interfaces.
	// Disable the following clocks:  DAC, CAN1&2, I2C1-3, UART4&5, USART2&3, SPI2&3, window watchdog,
	// timers 2-7 & 12-14.
  	RCC->APB1ENR = RCC_APB1ENR_PWREN;

  	// Enable the clock to the system configuration controller
  	// used to map EXTI interrupts to specific port pins
  	// Disable the following clocks:  timers 9-11, SPI1, SDIO, ADC1-3, USART1&6, timers 1&8.
	RCC->APB2ENR = RCC_APB2ENR_SYSCFGEN;

  	// set the PSIZE bits in the FLASH_CR register for writing FLASH memory
  	// wait here for the flash memory to become available for writing
  	while(FLASH->SR & FLASH_SR_BSY)
     ;	

	// set the FLASH program size to 32 bits which is appropriate for the
  	// 3.3VCC operating voltage and no Vpp
  	// This allows FLASH memory to be erased and programed properly from
  	// within the application
  	UnlockFlashCR();            		// unlock the FLASH_CR register for writting
  	FLASH->CR &= ~FLASH_CR_PSIZE_0; 	// set the PSIZE (program parallelism size) field to 32 bits
  	FLASH->CR |= FLASH_CR_PSIZE_1;	// Setting = b'10'.
  	LockFlashCR();              		// and relock the FLASH_CR register
	
	//  Enable WRITE access to battery-backed RAM area:
	//  Set the "Disable Backup Protection" bit -- we leave the backup domain unlocked all the time.
	OpenBackupDomainAccess();			// allow access to the backup domain peripherals
  	SetBackupSRAMpower(BUP_ON);     	// power up and enable the 4KB backup SRAM
  	
  	// initialize the inter-app comm arguments
  	//
  	// *****  WARNING   *****
  	//
  	// inter-app arguments access may be performed ONLY AFTER the call
  	// to InitInterAppPointers(). Otherwise the system will be crashed!
  	InitInterAppPointers();     		// init the inter-app argument pointers
//	*p_OperationStatus = NO_STATUS;
  
  	//target_init();              // Sets interrupt priority groupings.
   NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

  	// initialize the IO ports
  	InitGpioA();                // init io port a
  	InitGpioB();                // init io port b
  	InitGpioC();                // init io port c
  	InitGpioD();                // init io port d
  	InitGpioE();                // init io port e
  	InitGpioF();                // init io port f
  	InitGpioG();                // init io port g
  	InitGpioH();                // init io port h
  	InitGpioI();                // init io port i

	InitSPI2();				// init the SPI2 port. Used to drive the display.
	InitStrobeLight();	// init "Alarm" output used for deaf support.
	InitKeyPorts();		
	
	// Enable hardware timer only if the system is using these general purpose timers.
#if (MAX_SYS_TIMERS != 0)
	InitTimer2();               // system software timers and display timer
#endif
		
  	InitTimer4();		// Speaker - PWM generation.
  	InitDac1();			// Speaker - Volume control.
  	InitSPI1();       // Init the SPI1 port. Used to drive IO board IO
  	InitADC();			// Internal ADC:  Enable interface clock, use PCLK2/2 for 18 MHz ADC clock,
							// power ADC, and enable CPU, Vref, and battery ADC channels. 

	InitRTC(FALSE);   // init the real-time-clock, do not force init	
	initCRC();

	initSafetyCircuits();
	
//	if(DebugMon > 0)
// 	MONinitUsart();           // init the debug monitor USART


 /*
	// PF8 is also used as the deaf support ouput pin; so, disable deaf support when debugging with PF8.	

	// DEBUG: Set up pins on the P10 connector as gp outputs for testing.
	// Incorrect P10 connector labels: PF1 on pin1 and PF6 on pin2.
	// Actual pins: PF6 on pin1 and PF8 on pin2.
	// These outputs go through a translator chip with direction control on PC2.
	
// ---------------------- PORTF - DEBUG -----------------------------------------------------------

	// AND off the old mode configuration.
	GPIOF->MODER &= ~(GPIO_MODER_MODER6 | GPIO_MODER_MODER8); 	
	// and or in the setup desired (all outputs).	
	GPIOF->MODER |= (GPIO_MODER_MODER6_0 | GPIO_MODER_MODER8_0);	
	// set the output type to push/pull (clear bit).	
	GPIOF->OTYPER &= ~(GPIO_OTYPER_OT_6 | GPIO_OTYPER_OT_8);	
	// set to lowest speed:
	GPIOF->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR6 | GPIO_OSPEEDER_OSPEEDR8);
	// no pull-up or pull-down	
	GPIOF->PUPDR &= ~(GPIO_PUPDR_PUPDR6 | GPIO_PUPDR_PUPDR8); 	
	// start out with output level low.
	GPIOF->BSRRH = (BIT6 | BIT8);
	
// ---------------------- PORTC - DEBUG -----------------------------------------------------------
	// Outputs PF6 and PF8 are fed into a translator chip.
	// The direction of that translator chip is controlled by PC2.  Configure PC2 as an output and
	// set the line high so that the translator pins are outputs.
	
	// AND off the old mode configuration.
	GPIOC->MODER &= ~(GPIO_MODER_MODER2);
	// and or in the setup desired (output).
	GPIOC->MODER |= (GPIO_MODER_MODER2_0);
	// set the output type to push/pull (clear bit).
	GPIOC->OTYPER &= ~(GPIO_OTYPER_OT_2);
	// no pull-up or pull-down
	GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR2);
	// set the output high
	GPIOC->BSRRL = BIT2;
	// ----------------------------------------------------------------------------------------	
*/	

  // point the vector table base address to the main application vector table
  SCB->VTOR = APP_START;
	
	__enable_irq();	// unmask all global interrupts
}



/*
void CreateAppTasksSemsQueues(void)
//
// Create the application tasks and their associated RTOS managed semephores
// queues and other objects. All RTOS managed objects created and initialized
// here are declared in vars.h under the heading "Task Objects and Constants"
//
//
// Receives:  void
//
// Returns:   void
//
{
  // LED flasher task creation
  // this task runs periodically by blocking on vTaskDelayUntil()
  // instead of a semephore
  xTaskCreate(vLedFlasherTask,          // function implementing the task
              "Flasher_Task",           // ASCII task identifier
              LED_FLASH_TASK_STACKSIZE, // task stack size
              NULL,                     // task parameters pointer
              LED_FLASH_TASK_PRIORITY,  // task priority
              &LedFlashHandle);         // task handle

  // -----------------------------------------------------------------------

  // create the console Key Scan task
  // this task runs periodically by blocking on vTaskDelayUntil()
  // instead of a semephore
  xTaskCreate(vKeyScanTask,             // function implementing the task
              "KeyScan_Task",           // ASCII task identifier
              KEYSCAN_TASK_STACKSIZE,   // task stack size
              NULL,                     // task parameters pointer
              KEYSCAN_TASK_PRIORITY,    // task priority
              &KeyScanHandle);          // task handle

  // -----------------------------------------------------------------------

  // create the console Display High Level task
  // this task runs periodically by blocking on vTaskDelayUntil()
  // instead of a semephore
  xTaskCreate(vDisplayTaskHL,           // function implementing the task
              "DisplayHL_Task",         // ASCII task identifier
              DISPLAYHL_TASK_STACKSIZE, // task stack size
              NULL,                     // task parameters pointer
              DISPLAYHL_TASK_PRIORITY,  // task priority
              &DisplayHLHandle);        // task handle

}
*/



/*
uint16_t SetDisplayRefreshRate(uint16_t drr)
//
// Sets the display refresh rate to the desired rate sent in 'drr'.
//
// Timer3 controls the refresh timing via an interrupt. There are 14 dot
// rows on the display and all 14 rows must be refreshed within the display's
// refresh period. Timer 3 is initialized to the dot row refresh period which
// is the display refresh period divided by 14
//
// Another way to put it is that the dot row frequency must be 14 times the
// display refresh frequency.
//
// To setup timer3 as the dot row period interrupt the TIM3->ARR register must
// be initialized to provide this periodic interrupt. Timer3's  prescaler is
// driven at 36MHz. 99 is written to the prescaler count register to output a
// 360KHz clock to Timer3's count register. With this info the value to write
// into Time3's ARR register is derived by the following formula:
//
// TIM3->ARR = (360,000 / (Desired Refresh Rate * 4))
//
//
// Receives:  void
//
// Returns:   void
//
{
uint16_t rr;
uint16_t tmrval;

  	rr = (drr * 4);              // calculate the divisor
  	tmrval = 360000 / rr;         // calculate the TRIM3->ARR value needed

  	// round up if the remainder of the division is greater than .5 * divisor
  	if((360000 % rr) >= (rr >> 1))
   	tmrval++;

  	// Return the count value 
	return(tmrval);
}
*/


void HardwareShutDown(void)
/*
// Shuts down all hardware that would generate an interrupt in preparation
// for a software reboot without a system reset.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // the usb interface must be powered down prior to the reboot to allow any
  // usb drive left in the usb socket to reset during the system reboot
  GPIOA->BSRRL = BIT8;            // set bit 8's output (turn off VBUS)
  GPIOA->OTYPER &= ~0x00000100;   // make BIT 8 output type PUSH/PULL
  GPIOA->MODER &= ~0x00030000;    // AND off the previous GPIO mode value
  GPIOA->MODER |= 0x00010000;     // make bit 8 a general purpose output

  // >>> USB shutdown delay not needed, per email to Greg from HCC.
  // necessary delay here to allow the USB VBUS to power down
  // Delay(1 SECONDS);

  // shut down USART6 and its IRQ
  RCC->APB2RSTR |= RCC_APB2RSTR_USART6RST;  // reset usart6
  RCC->APB2RSTR &= ~RCC_APB2RSTR_USART6RST;
  RCC->APB2ENR &= ~RCC_APB2ENR_USART6EN;    // turn off the clock to usart3
  NVIC_DisableIRQ(USART6_IRQn);             // mask its IRQ
  NVIC_ClearPendingIRQ(USART6_IRQn);        // clear any pending IRQ

  // shut down USART3 and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_USART3RST;  // reset usart3
  RCC->APB1RSTR &= ~RCC_APB1RSTR_USART3RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_USART3EN;    // turn off the clock to usart3
  NVIC_DisableIRQ(USART3_IRQn);             // mask its IRQ
  NVIC_ClearPendingIRQ(USART3_IRQn);        // clear any pending IRQ

  __disable_irq();            // mask all global interrupts

  // shut down the sys tick timer and its IRQ
  *(NVIC_SYSTICK_CTRL) = 0x00000004;        // stop the sys tick timer
  NVIC_DisableIRQ(SysTick_IRQn);            // mask its IRQ
  NVIC_ClearPendingIRQ(SysTick_IRQn);       // clear any pending IRQ

  // shut down the OTG-FS (USB Full Speed Module) and its IRQs
  RCC->AHB2RSTR |= RCC_AHB2RSTR_OTGFSRST;   // reset the OTGFS
  RCC->AHB2RSTR &= ~RCC_AHB2RSTR_OTGFSRST;
  RCC->AHB2ENR &= ~RCC_AHB2ENR_OTGFSEN;     // disable the OTGFS clock
  NVIC_DisableIRQ(OTG_FS_WKUP_IRQn);        // mask its IRQs
  NVIC_DisableIRQ(OTG_FS_WKUP_IRQn);
  NVIC_ClearPendingIRQ(OTG_FS_WKUP_IRQn);   // clear any pending OTG_FS IRQs
  NVIC_ClearPendingIRQ(OTG_FS_IRQn);

  // --- SHUT DOWN HARDWARE TIMERS ---
  
  // shut down Timer2 and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_TIM2RST;    // reset timer2
  RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM2RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_TIM2EN;      // turn off the clock to timer2
  NVIC_DisableIRQ(TIM2_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(TIM2_IRQn);          // clear any pending IRQ

  // shut down Timer3 and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_TIM3RST;    // reset timer3
  RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM3RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_TIM3EN;      // turn off the clock to timer3
  NVIC_DisableIRQ(TIM3_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(TIM3_IRQn);          // clear any pending IRQ

  // shut down Timer4 and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_TIM4RST;    // reset timer4
  RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM4RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_TIM4EN;      // turn off the clock to timer4
  NVIC_DisableIRQ(TIM4_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(TIM4_IRQn);          // clear any pending IRQ in the NVIC

  // shut down Timer5 and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_TIM5RST;    // reset timer5
  RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM5RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_TIM5EN;      // turn off the clock to timer5
  NVIC_DisableIRQ(TIM5_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(TIM5_IRQn);          // clear any pending IRQ in the NVIC

  // Shut down Timer7 (Modbus) and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_TIM7RST;    // reset timer7
  RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM7RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_TIM7EN;      // turn off the clock to timer7
  NVIC_DisableIRQ(TIM7_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(TIM7_IRQn);          // clear any pending IRQ in the NVIC  

// --- END OF SHUTTING DOWN HARDWARE TIMERS ---

  // THE ADC MUST BE SHUT DOWN AFTER TIMER3 IS SHUTDOWN.
  // If the ADC is shutdown before timer 3 than a hang condition can occur where the 300 Hz routine is 
  // called and an internal cpu temperature reading is requested from the adc.  The adc cannot respond 
  // because it is turned off and thus the control will reset.

  // stop ADC conversions and IRQs
  RCC->APB2RSTR |= RCC_APB2RSTR_ADCRST;     // reset the adc
  RCC->APB2RSTR &= ~RCC_APB2RSTR_ADCRST;

  // disable the clock to the adc
  RCC->APB2ENR &= ~(RCC_APB2ENR_ADC1EN | RCC_APB2ENR_ADC2EN | RCC_APB2ENR_ADC3EN);
  NVIC_DisableIRQ(ADC_IRQn);                // mask its IRQ
  NVIC_ClearPendingIRQ(ADC_IRQn);           // clear any pending IRQ
  // NOTE:  This project only uses ADC1; but, good practice to disable all ADC's and then let application
  // choose what ADC's to turn on.
  
  // shut down SPI2 and its IRQ
  RCC->APB1RSTR |= RCC_APB1RSTR_SPI2RST;    // reset the SPI2 module
  RCC->APB1RSTR &= ~RCC_APB1RSTR_SPI2RST;
  RCC->APB1ENR &= ~RCC_APB1ENR_SPI2EN;      // disable the clock to SPI2
  NVIC_DisableIRQ(SPI2_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(SPI2_IRQn);          // clear any pending IRQ

  // shut down SPI1 and its IRQ
  RCC->APB2RSTR |= RCC_APB2RSTR_SPI1RST;    // reset the SPI1 module
  RCC->APB2RSTR &= ~RCC_APB2RSTR_SPI1RST;
  RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;       // disable the clock to SPI1
  NVIC_DisableIRQ(SPI1_IRQn);               // mask its IRQ
  NVIC_ClearPendingIRQ(SPI1_IRQn);          // clear any pending IRQ

  // shut down DMA controller 2
  RCC->AHB1RSTR |= RCC_AHB1RSTR_DMA2RST;    // reset DMA controller 2
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_DMA2RST;
  RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;       // disable the clock to DMA2
}


void ExitToBootLoader(void)
/*
// Exits the main application by rebooting to the bootloader application.
//
// The bootloader and the application are two completely separate projects
// that do not share code resources. Therefore booting to the bootloader is
// a complete system reboot very similar to a power on reset with one exception.
// The power is not cycled and before the boot (call to startup code) to the
// bootloader the Vector Table base address register is re-written to reflect
// the base address of the bootloader's vector table base at 0x08000000.
//
// The default power on or system reset vector table base address is at
// 0x08000000. This is the bootloader's vector table and the system always
// comes up from a reset or power up to the bootloader.
//
// This reboot is accomplished entirely in software without an actual system
// reset. Therefore the
//
// Receives:  void
//
// Returns:   void
*/
{
  vTaskSuspendAll();            // stop the RTOS scheduler

  // reset the application's arguments to the bootloader
  //  ResetInterAppArguments();

  // prepare the system for a power on software reboot without a system
  // hardware reset
  HardwareShutDown();
  CloseBackupDomainAccess();    // close the backup domain to writes

	// Cause a system reset to jump to the boot loader.
	NVIC_SystemReset();

#if 0
  // NOTE: This is old way -- didn't seem to work right.
  // Would get a Watchdog reset after a time and end up in bootloader anyway, but now how we intended.

  // cause the ARM Core to switch to the Main Stack
  __set_CONTROL(*(__IO uint32_t *) 0x00000000);

  // point the vector table base address to the bootloader vector table
  SCB->VTOR = BOOT_START;

  // set the stack pointer to the bootloader's stack
  AppAddress = *(__IO uint32_t *) (BOOT_START + 4);

  // init the function pointer to the bootloaders's startup code
  BootToApp = (p_v_Func_v) AppAddress;

  // initialize the Main Stack Pointer to the application's Main Stack
  __set_MSP(*(__IO uint32_t *) BOOT_START);

  // call the bootloader's startup code (No Return). The system is
  // rebooted with the bootloader by software without issuing a system
  // reset.
  BootToApp();
#endif
}

/*
void GetMONpointers(MON Monp, xSemaphoreHandle *cnt_sem_char_rx)
//
// Called by the application code to set its debug monitor pointers to the
// USART used for the debug monitor.
//
//
// Receives:  pMON - debug monitor pointer structure
//
// Returns:   void
//
{
  CntSem_CharReceived = cnt_sem_char_rx;

#if DebugMon == 3
  Monp.MONinitUsart = Usart3AsynchInit;
  Monp.MONputChar = US3PutChar;
  Monp.MONputString = US3PutString;
  Monp.MONgetChar = US3GetChar;
  Monp.MONgetString = US3GetString;
  Monp.MON_Tx_active = &Tx3_active;
#endif    // DebugMon == 3

#if DebugMon == 6
  Monp.MONinitUsart = Usart6AsynchInit;
  Monp.MONputChar = US6PutChar;
  Monp.MONputString = US6PutString;
  Monp.MONgetChar = US6GetChar;
  Monp.MONgetString = US6GetString;
  Monp.MON_Tx_active = &Tx6_active;
#endif    // DebugMon == 6
}
*/

// >>>DEBUG cjv
// assert_failed - range checks values passed to functions.
// vApplicationStackOverflowHook - returns the task whose stack has overflowed.

uint8_t FileName[255];
uint32_t LineNum;

void assert_failed(uint8_t* file, uint32_t line)
{
	// Parameter checker when in Debug.
	// Get here if a parameter was not in range.	
	LineNum = line;
	strncpy ((char*)FileName, (char const*)file, 30);	
}	

void vApplicationStackOverflowHook( xTaskHandle pxTask, signed char *pcTaskName )
{
	strncpy ((char*)FileName, (char const*)pcTaskName, 30);	
}


