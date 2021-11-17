// ------------------------------------------------------------------------------------------------
//
//
//                         m b M o d b u s P a c k e t H a n d l e r . h
//
//  This module implements the high-level Modbus packet handling routines.  The low-level UART
//  routines take care of receiving a Modbus packet and notifying the high-level routines when a
//  packet has been received.  These routines validate and analyze the received packet, construct
//  a reply packet, if necessary, and finish by setting the modbus.state to "READY TO SEND" or to
//  "NO REPLY", as appropriate.
//
// ------------------------------------------------------------------------------------------------

#ifndef MBMODBUSPACKETHANDLER_H			//  include guard
#define MBMODBUSPACKETHANDLER_H





#endif // MBMODBUSPACKETHANDLER_H
