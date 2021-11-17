#ifndef MBMODBUSPACKETHANDLER_H
#define MBMODBUSPACKETHANDLER_H

// Function prototypes:
void processModbusCommand ( void );
uint16_t crc16fast( uint8_t *msg_ptr, uint8_t data_len );

#endif // MBMODBUSPACKETHANDLER_H