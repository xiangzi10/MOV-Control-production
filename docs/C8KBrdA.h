/*
//  TigerBoard Rev A.h                (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - Bootloader
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.2
//
// ***************************************************************************
//
//  Purpose:
//
//  Hardware I/O and bit position definitions For the STmicro STM3210C-EVAL.
//
// ***************************************************************************
*/

// this board's assembly number *** MUST NOT EXCEDE 8 CHARACTERS ! ***
#define THIS_ASSEMBLY    "7680541"



#define FALSE   (0)
#define TRUE    (!(FALSE))

#define OFF     FALSE
#define ON      TRUE


// Switch input port masks
#define PORTB_SWITCH_MASK     0x13a0
#define PORTD_SWITCH_MASK     0xff00
#define PORTE_SWITCH_MASK     0x3003
#define PORTF_SWITCH_MASK     0x0038
#define PORTG_SWITCH_MASK     0xc00c



typedef uint32_t    SYSTMR;


// Debug Monitor Port power-on setup
#define DebugMon 6      // 0, 3 or 6. 0 = unassigned, 3 = USART3, 6 = USART6

#define _SLEEP    __asm ("WFI")   // put the MCU core to sleep


// FAT drive volumes
#define DRV_A   0         // drive A:\ = SD card, volume 0
#define DRV_B   1         // drive B:\ = USB thumb drive, volume 1

// value to wright to the SCB->AIRCR register to force a processor reset
#define SYSTEM_RESET_REQUEST  0x05fa0004


// bit position definitions
#define BIT0    0x00000001      //  00000000000000000000000000000001b
#define BIT1    0x00000002      //  00000000000000000000000000000010b
#define BIT2    0x00000004      //  00000000000000000000000000000100b
#define BIT3    0x00000008      //  00000000000000000000000000001000b
#define BIT4    0x00000010      //  00000000000000000000000000010000b
#define BIT5    0x00000020      //  00000000000000000000000000100000b
#define BIT6    0x00000040      //  00000000000000000000000001000000b
#define BIT7    0x00000080      //  00000000000000000000000010000000b
#define BIT8    0x00000100      //  00000000000000000000000100000000b
#define BIT9    0x00000200      //  00000000000000000000001000000000b
#define BIT10   0x00000400      //  00000000000000000000010000000000b
#define BIT11   0x00000800      //  00000000000000000000100000000000b
#define BIT12   0x00001000      //  00000000000000000001000000000000b
#define BIT13   0x00002000      //  00000000000000000010000000000000b
#define BIT14   0x00004000      //  00000000000000000100000000000000b
#define BIT15   0x00008000      //  00000000000000001000000000000000b
#define BIT16   0x00010000      //  00000000000000010000000000000000b
#define BIT17   0x00020000      //  00000000000000100000000000000000b
#define BIT18   0x00040000      //  00000000000001000000000000000000b
#define BIT19   0x00080000      //  00000000000010000000000000000000b
#define BIT20   0x00100000      //  00000000000100000000000000000000b
#define BIT21   0x00200000      //  00000000001000000000000000000000b
#define BIT22   0x00400000      //  00000000010000000000000000000000b
#define BIT23   0x00800000      //  00000000100000000000000000000000b
#define BIT24   0x01000000      //  00000001000000000000000000000000b
#define BIT25   0x02000000      //  00000010000000000000000000000000b
#define BIT26   0x04000000      //  00000100000000000000000000000000b
#define BIT27   0x08000000      //  00001000000000000000000000000000b
#define BIT28   0x10000000      //  00010000000000000000000000000000b
#define BIT29   0x20000000      //  00100000000000000000000000000000b
#define BIT30   0x40000000      //  01000000000000000000000000000000b
#define BIT31   0x80000000      //  10000000000000000000000000000000b


// enumeration for system drive status
enum
{
  DRIVE_PRESENT = 0,
  DRIVE_MISSING
};

// enumeration for FLASH file status
enum
{
  FILE_GOOD = 0,
  FILE_NOT_PRESENT,
  FILE_PRESENT_OLD,
  FILE_VERIFY_FAILURE
};

// enumeration for application file identification
enum
{
  APPFILE_NEW = 0,
  APPFILE_BACKUP
};

// enumeration for flash memory status
enum
{
  FLASH_GOOD = 0,
  FLASH_BLANK,
  FLASH_NOT_BLANK,
  FLASH_VERIFY_FAILURE,
  FLASH_ERASURE_ERROR
};

// enumeration for menus
enum
{
  UTILS_MENU = 0,
  UPDATE_MENU,
  RESTORE_MENU,
  EXPORT_MENU,
  NO_MENU
};

// enumeration for returning operation status to app
enum
{
  NO_STATUS = 0,
  OPERATION_SUCCESS,
  OPERATION_CANCELED,
  OPERATION_FAILED,
};

#define UNVERIFIED    0xff



// FLASH Program & Erase Controller (FPEC) constants
#define FLASH_KEYR_RDPRT_KEY    0x00a5
#define FLASH_KEYR_KEY1         0x45670123
#define FLASH_KEYR_KEY2         0xcdef89ab


// RCC_CSR register reasons for reset flags mask
#define REASONS_FOR_RESET_MASK  0XFE000000



// Board memory bounds constants
#define FLASH_START       0x08000000    // 1MB FLASH
#define FLASH_END         0x080fffff
#define SRAM_START        0x20000000    // 128KB SRAM
#define SRAM_END          0x2001ffff
#define BKPSRAM_START     0x40024000    // 4KB Backup SRAM
#define BKPSRAM_END       0x40024fff
#define APP_START         0x08020000    // start of application area in FLASH
#define FLASH_APP_MAX     0xc8000       // maximum code size / .hpf file size


// time constatnts for use with the system software timers
//
// usage example for a timer of 15 millie seconds:
//
// SYSTMR timer_status;   // declare a timer status var
//
// StartTimer(15 MILLIESECONDS, &timer_status);
//
// 'timer_status' always equals the time remaining in 100us units
// The started timer has lapsed when 'timer_status' = 0
//
#define MINUTES           * 600000
#define SECONDS           *  10000
#define MILLIESECONDS     *     10
#define TENTHMILLIES      *      1

#define SAMPLE_INTERVAL        3 SECONDS
#define ANTI_CYCLE_TIME        mbhr.u[CMP_ACT] MINUTES

#define NO_TIMER          0xff      // no timer started, all in use

// constants used with asynch comms
#define ESC       0x1b


// Key scan code definitions
//
// Edit the contents of 'uint8_t scancodes[]' below for the version of the
// control being used. Also change 'MAX_SCANCODES' to reflect the correct
// number of elements in 'scancodes[]'

#define NOT_USED            0       // currently PortB-7 & PortD-6
#define NUMBER_1_KEY        1       // PortD-15
#define NUMBER_2_KEY        2       // PortB-5
#define NUMBER_3_KEY        3       // PortG-15
#define NUMBER_4_KEY        4       // PortG-14
#define NUMBER_5_KEY        5       // PortG-13
#define NUMBER_6_KEY        6       // PortG-12
#define NUMBER_7_KEY        7       // PortG-11
#define NUMBER_8_KEY        8       // PortG-10
#define NUMBER_9_KEY        9       // PortG-9
#define NUMBER_10_KEY       10      // PortD-7

#define ACTION_1_KEY        11      // PortE-0
#define ACTION_2_KEY        12      // PortB-9
#define ACTION_3_KEY        13      // PortB-8
#define ACTION_4_KEY        14      // PortD-3
#define ACTION_5_KEY        15      // PortD-5
#define ACTION_6_KEY        16      // PortD-4

#define INFO_KEY            17      // PortD-12
#define MENU_KEY            18      // PortE-1


// Error code definitions
#define NO_ERROR                    0
#define MEMORY_ALLOCATION_ERROR     0xae00
#define DISK_ERROR                  0xde00
#define DISK_A_ERROR                0xde01
#define DISK_B_ERROR                0xde02
#define FILE_CREATION_ERROR         0xfe00
#define FILE_OPEN_ERROR             0xfe01
#define FILE_WRITE_ERROR            0xfe02
#define INVALID_FILE                0xfe03

#define FLASH_ERASE_ERROR           0xaf00
#define FLASH_WRITE_ERROR           0xaf01

#define BAD_CONTROL                 0xbc00
#define BAD_CONTROL_FLASH           0xbc01
#define BAD_CONTROL_IOCTRL          0xbc02
#define BAD_CONTROL_IOBRD           0xbc03



// constants for date calculation
#define SECS_PER_MINUTE           60
#define SECS_PER_HOUR           3600
#define SECS_PER_DAY           86400
#define SECS_PER_YEAR       31536000
#define SECS_PER_LEAPYR     31622400


// Modbus Constants
// commands from the user interface board
#define READ_HOLDING_REGISTERS      0x03
#define PRESET_SINGLE_REGISTER      0x06
#define PRESET_MULTIPLE_REGISTERS   0x10

// indexes into the Bus master command
#define FUNCI           0x01
#define SALOI           0x03
#define NUMPLOI         0x05
#define REGAHII         0x02
#define REGALOI         0x03
#define PRESETHII       0x04
#define PRESETLOI       0x05
#define BCI             0x06