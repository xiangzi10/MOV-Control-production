// Flash_public.h

#ifndef FLASH_PUBLIC_H
#define FLASH_PUBLIC_H

#define MAX_FLASH_SECTORS     11
#define APP_START_SECTOR        5

#define BLANK                 TRUE
#define NOT_BLANK             FALSE

// Module variables made external for the application
//
extern const uint32_t FlashSectorAddresses[MAX_FLASH_SECTORS + 1];
extern const uint32_t FlashSectSize[MAX_FLASH_SECTORS + 1];
extern uint8_t SectorBlankStatus[MAX_FLASH_SECTORS + 1];

// Module function prototypes made external for the application
//
// uint8_t WriteFlashData(uint32_t *, uint32_t *, uint32_t);
uint8_t BlankCheckSector(uint8_t);
uint8_t EraseFlashSector(uint8_t);
// void UnlockFlashCR(void);
// void LockFlashCR(void);


#endif // FLASH_PUBLIC_H
