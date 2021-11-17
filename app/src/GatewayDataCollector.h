/********************************************************************************************************
 *	GatewayDataCollector.h
 *
 *	NOTICE:  All information contained herein is, and remains the property of Henny Penny.  The
 *	intellectual and technical concepts contained herein are proprietary to Henny Penny and may be covered
 *	by U.S. and Foreign Patents, patents in process, and are protected by trade secret or copyright law.
 *	Dissemination of this information or reproduction of this material, in whole or in part, is strictly
 *	forbidden unless prior written permission is obtained from Henny Penny.
 *	Copyright © 2019-2021 Henny Penny Corporation, Eaton, OH 45320, USA.  All Rights Reserved.
 *
 *******************************************************************************************************/


#ifndef GATEWAY_DATA_COLLECTOR_H_
#define GATEWAY_DATA_COLLECTOR_H_

#include <stdint.h>
#include <stdbool.h>

enum cook_signal {
	COOK_SIGNAL_NONE = 0,

	COOK_SIGNAL_START = 1,

	COOK_SIGNAL_STOP_A = 2,
	COOK_SIGNAL_STOP_B = 3,
	COOK_SIGNAL_STOP_C = 4,
	COOK_SIGNAL_STOP_D = 5,

};

struct cook_signal_record {
	enum cook_signal left_side_signal;
	uint8_t left_timer;
	uint8_t left_prod_num;
	enum cook_signal right_side_signal;
	uint8_t right_timer;
	uint8_t right_prod_num;

};

struct qtt_input_record {
	uint8_t flag;
	uint8_t value;
	uint8_t which_side;
	uint8_t tmr_num;
};

struct recovery_test_record {
	uint8_t left_complete_alarm;
	uint8_t right_complete_alarm;
	uint8_t left_result;
	uint8_t right_result;
};

struct alarms_type {

	bool left_alarm_sta;
	bool right_alarm_sta;
};

struct alarms {

	struct alarms_type recovery_alarm;   /* recovery test is longer than 90 seconds */
	struct alarms_type temp_low_alarm; 	 /* temperature is extremely low */
	struct alarms_type temp_high_alarm;	 /* temperature is above 400F */
	struct alarms_type lost_power_alarm; /* power is lost */
};

struct oil_filtered_record {

	uint8_t  which_day;
	uint8_t  left_cnt;
	uint8_t  right_cnt;
};


/* Global variables for Modbus */
extern struct alarms gd_alarms;
extern struct cook_signal_record ck_signal;
extern struct recovery_test_record recovery_test;
extern struct qtt_input_record qtt_input;

void gateway_data_clean(void);

#endif /* GATEWAY_DATA_COLLECTOR_H_ */
