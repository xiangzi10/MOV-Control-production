// Task_LEDFlasher.h

#ifndef LED_FLASHER_H
#define LED_FLASHER_H

// External variables:
extern xTaskHandle LedFlashHandle;

// function prototypes:
void vLedFlasherTask(void *pvParameters);

#endif // LED_FLASHER_H