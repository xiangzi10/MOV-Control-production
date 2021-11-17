/********************************************************************************************************
 *	GatewayDataCollector.c
 *
 *	NOTICE:  All information contained herein is, and remains the property of Henny Penny.  The
 *	intellectual and technical concepts contained herein are proprietary to Henny Penny and may be covered
 *	by U.S. and Foreign Patents, patents in process, and are protected by trade secret or copyright law.
 *	Dissemination of this information or reproduction of this material, in whole or in part, is strictly
 *	forbidden unless prior written permission is obtained from Henny Penny.
 *	Copyright © 2019-2021 Henny Penny Corporation, Eaton, OH 45320, USA.  All Rights Reserved.
 *
 *******************************************************************************************************/

/* Fryer Status --- left_vat.fryer_mode, right_vat.fryer_mode */
/* Recovery Test --- left_vat.last_recovery_test_secs */
/* Equipment Utilize --- Left_vat.cooking_right_now */
//#include "FryrMode.h"

/* Serial Number of Fryer --- void getFryerSerialNumberText.c */
//#include "mbModbusPacketContent.h"

/* Cook Start/Stop --- cook_signal */
/* Auto Trigger Hood */
//#include "CookMode.h"

/* Recovery Test --- sys3.recovery_test_limit_secs */
/* Recovery Alarm --- sys3.recovery_test_limit_secs */
/* Alarm Lost Power --- can be inferred if the recovery test fails */
/* Checkpoint */
//#include "SysParms.h"
//#include "OutpCtrl.h"

/* Frying Record --- stats2.prod_cook_cnt[b] */
/* Oil Filtration Check --- stats3.day_left_vat_filrered_cnt[] */
/* Power Consumption --- stats1.left_heat_on_secs */
//#include "Stats.h"

/* Alarm Temp Low */
//#include "ActivityLog.h"

/* Alarm High Temp --- check for sys_err_code */
//#include "Errors.h"

/* Include in day of week Marco */
//#include "tK_TimeKeeper.h"

#include <stdlib.h>
#include "string.h"

#include "GatewayDataCollector.h"



struct cook_signal_record ck_signal = {
		.left_side_signal = COOK_SIGNAL_NONE,
		.left_timer = 1,
		.left_prod_num  = 0,
		.right_side_signal = COOK_SIGNAL_NONE,
		.right_timer = 1,
		.right_prod_num  = 0,
};

struct recovery_test_record recovery_test = {
	.left_complete_alarm = 0,
	.right_complete_alarm = 0,
	.left_result = 0,
	.right_result = 0
};

struct qtt_input_record qtt_input = {
	.flag = 0,
	.value = 0,
	.which_side = 0,
	.tmr_num = 0
};

struct alarms gd_alarms;

void gateway_data_clean(void)
{
	//memset(&ck_signal, 0, sizeof(struct cook_signal_record));
	memset(&recovery_test, 0, sizeof(struct recovery_test_record));
}

//struct oil_filtered_record gd_filtered_record[DAYS_IN_WEEK];
