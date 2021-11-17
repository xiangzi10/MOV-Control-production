// Task_LineEdit.h

#ifndef TASK_LINE_EDIT_H
#define TASK_LINE_EDIT_H

// external variables:
extern xTaskHandle EdLinHandle;

extern xSemaphoreHandle CntSem_CharReceived;

extern char cmdline[80];

// Function prototypes:
void vLineEditTask(void *pvParameters);

#endif // TASK_LINE_EDIT_H