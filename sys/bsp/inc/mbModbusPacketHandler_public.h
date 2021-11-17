#ifndef MBMODBUSPACKETCONTENT_PUBLIC_H
#define MBMODBUSPACKETCONTENT_PUBLIC_H

//  McDonalds LonWorks Specific Defines


// Temperature Units
#define UU_ENGLISH 0
#define UU_METRIC 1
#define UU_NUL -1


// Alarm Values
#define AL_OFF 0
#define AL_LOW 1
#define AL_MED_LOW 2
#define AL_MED 3
#define AL_MED_HIGH 4
#define AL_HIGH 5
#define AL_NUL -1

// Equipment Type
#define ET_GAS 0
#define ET_ELECTRIC 1
#define ET_PROPANE 2
#define ET_NUL -1

// Language Codes
#define LA_ENGLISH            0         // Mandatory
#define LA_CANADIAN_FRENCH    1         // Optional
#define LA_AUSTRALIAN         2         // Optional
#define LA_ITALIAN            3         // Optional
#define LA_FRENCH             4         // Mandatory
#define LA_SPANISH            5         // Mandatory
#define LA_GERMAN             6         // Optional
#define LA_PORTUGUESE         7         // Optional
#define LA_DUTCH              8         // Optional
#define LA_JAPANESE           9         // Optional

#define LA_SWEDISH_UNOFFICIAL 10        // (not even listed)
#define LA_RUSSIAN_UNOFFICIAL 11        // (not even listed)

#define LA_NUL -1

#define LA_MAX_VALUE 11

// Vat Event
#define VE_NONE 0
#define VE_COOK_START 1
// #define VE_SMALL_START 2
// #define VE_MEDIUM_START 3
// #define VE_LARGE_START 4
// #define VE_DUTY1 5
// #define VE_DUTY2 6
#define VE_CYCLE_COMPLETE 7
// #define VE_QUALITY_EVENT 8
// #define VE_DUTY1_ACK 9
// #define VE_DUTY2_ACK 10
// #define VE_CK_CMPL_ACK 11
// #define VE_QUALITY_ACK 12
// #define VE_TIMER_UPDATE 13
// #define VE_DUTY3 14
// #define VE_DUTY4 15
// #define VE_DUTY3_ACK 16
// #define VE_DUTY4_ACK 17

//  These items are not actual Vat Events; but, we use the
//  Vat Event queue to send other event info to the gateway.
#define VE_LONWORKS_VAT_CONFIG_CHANGED 97
#define VE_LONWORKS_VAT_MENU_CHANGED 98
#define VE_LONWORKS_SERVICE_PIN 99
#define VE_NUL -1

// Vat Position
#define VP_LEFT1 0
#define VP_LEFT2 1
#define VP_RIGHT1 2
#define VP_RIGHT2 3
#define VP_NUL -1

/*
// Vat State
#define VS_OFF 0
#define VS_ON 1 
// #define VS_WARM_WAIT 2
// #define VS_COOKING 3
// #define VS_MELT 4
// #define VS_CLEAN 5
#define VS_FILTER 6
// #define VS_DRAIN 7
#define VS_BOIL_OUT 8
#define VS_IDLE	9
#define VS_NUL -1
*/

// Quality Timer Event
#define QE_OFF 0
#define QE_TIMER_START 1
#define QE_TIMER_STOP 2
#define QE_TIMER_DUTY 3
#define QE_TIMER_EXPIRE 4
#define QE_TIMER_UPDATE 5
#define QE_TIMER_DUTY_ACK 6
#define QE_TIMER_EXPIRE_ACK 0
#define QE_OFF 0

// Function prototypes:
void modbus_send_unsolicited_test_packet( uint8_t * slaveAddressPtr );

void getRunTimeParameters( uint8_t * destPtr );
void getFryerConfigParameters( uint8_t * destPtr );

//---------------------------------------------------------------------------------------
//  _ q u e u e _ e v e n t 
//
//----------------------------------------------------------------------------------------

void _queue_event (uint8_t q_code, cook_tmr_type *c_tmr_ptr);

uint8_t RangeCheckProductValues( uint8_t * valuePtr );

void setFryerCfg(uint8_t * firstAddressInPacketPtr, uint8_t * rightSideProdBtnPtr, 
					  uint8_t * leftSideProdBtnPtr);

#endif // MBMODBUSPACKETCONTENT_PUBLIC_H