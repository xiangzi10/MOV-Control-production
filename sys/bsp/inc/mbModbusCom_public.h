// ------------------------------------------------------------------------------------------------
//
//
//                         m b M o d b u s C o m _ p u b l i c . h
//
//  This module implements the low-level Modbus protocol for sending and receiving packets.
//  Modbus is a Master-Slave protocol, and we are acting as the slave device, responding to
//  commands received from a master device.
//
// ------------------------------------------------------------------------------------------------

#ifndef MBMODBUSCOM_PUBLIC_H			//  include guard
#define MBMODBUSCOM_PUBLIC_H

#include <stdint.h>

// ************************************************************************************************
// BSP rountines available to APP.
// ************************************************************************************************

void mbModbusPowerUpInit( void );

void mbAckPacket( void );

void getRcvdGoodPacketStats(uint8_t * dataPtr1, uint8_t * dataPtr2, uint16_t * dataPtr3);

void mbRunModbusCommunications( uint16_t enabled, int16_t mainSlaveAddress, int16_t altSlaveAddress );

void _queue_gateway_event( uint8_t q_code, uint8_t prod_idx );

// ************************************************************************************************
// Call back functions.  Defined in app called by bsp.
// ************************************************************************************************

uint8_t getRegisterData( uint8_t * dataPtr, uint16_t _reg_id, uint8_t _num_regs );
uint8_t setRegisters(uint8_t * firstAddressInPacketPtr, uint16_t _reg_id, uint8_t _num_regs);

void setupWinkDisplay (void);
uint8_t getTestPacketContent (char * dataPtr);

void getProductData(uint8_t * destPtr, uint8_t prodIndex);
prod_type * getProductAddress (uint8_t prodIndex);
void getGlobalFilterSettings (uint8_t * destPtr);

uint8_t GetTimer (cook_tmr_type * c_tmr_ptr);

// Set routines:
void setGlobalFilterValues(uint8_t * destPtr);
void setProductRecord(prod_type* newProductRecordPtr, uint8_t prodIndex);

#endif // MBMODBUSCOM_PUBLIC_H