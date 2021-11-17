// Task_MainLoop.c

#include <stdint.h>
#include "LovBoard.h"
#include "LegacyMain.h"
#include "Watchdog_public.h"
#include "api_hcc_mem.h"
#include "api_usb_host.h"
#include "api_usbh_synopsys_otg.h"
#include "api_usbh_mst.h"
#include "api_scsi.h"
#include "api_mdriver_mmcsd.h"
#include "api_mdriver_mst.h"

#include "api_fat.h"

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
//#include <queue.h>
//#include <semphr.h>

#include "eeFileIo.h"


// extern vQueueAddToRegistry( usbh_pmgr_event, "USB_PMGR_EVENT" );
#include <queue.h>
extern xQueueHandle usbh_pmgr_event;

uint8_t			gSDCardEjected = FALSE;

long Result;

long Results[25];


// >>> Ask harold about this function, formerly part of TaskParse.c.  cjv.
void scsi_state_cb ( uint8_t unit, uint8_t state )
{
  (void)unit;
  (void)state;
}


void vMainTask(void *pvParameters)
/*
// Runs as it can at the lowest task priority (1 above the idle task).
//
//
// Receives:  *pvParameters - pointer to task parameter(s)
//
// Returns:   void
*/
{
//	long Result = 0;
	Result = 0;
	
//	wdogReloadWatchdogTimer();
	
/* Add in with boot loader
	//  Capture the "just came from bootloader" info (if using a bootloader).
	//  DataLog routines might log this data into Activity Log.
	if ( I_AM_STANDALONE_APP )
	{
		hardPowerUp_RCC_CSR = RCC->CSR ;		//  get the bits that explain what caused the reset
		RCC->CSR |= RCC_CSR_RMVF;     		//  reset the "reset reason" bits
	}
	else
	{	//  Must have come here from bootloader
		InitInterAppPointers();
		hardPowerUp_RCC_CSR = *p_RCC_CSR_reg;
		hardPowerUp_sysFlags = *p_sysFlags;
	}	
*/
	
//---------------------------------------------------------------

	// this is where the HCC FAT, USB and SDIO drivers are initialised
	// After these initializations the usb and sdio volumes (disk drives)
	// are initialised (below)
	//sos_init();

	Results[0] = hcc_mem_init();
	Results[1] = usbh_init();									// init USB host
	Results[2] = usbh_hc_init(0, usbh_synopsys_otg_hc, 0);	// init USB host control, sets up USB port and VBUS pin.
	Results[3] = usbh_mst_init();								// init USB mass storage
	Results[4] = scsi_init();
	Results[5] = scsi_start();
	scsi_register_cb(scsi_state_cb);
	Results[6] = usbh_mst_start();		// start USB mass storage
	Results[7] = usbh_start();			// start USB host
	Results[8] = usbh_hc_start(0);		// start USB host controller, power VBUS.

	//---------------------------------------------------------------

	//  File System
	Results[9] = fs_init();

	//  Establish file system resources for this task
	Results[10] = f_enterFS();

	// init volume 0, drive A on the SDIO interface (micro SD).
	Results[11] = f_initvolume(DRV_A, mmcsd_initfunc, 0);

	


	// >>> Put a check in here, try x amount of times to init the volume and get a good result.
	
	// init volume 1, drive B on the USB host interface
	Results[12] = f_initvolume(DRV_B, mst_initfunc, 0);


	
	



	Results[13] = f_chdrive(DRV_A);             // log to drive a:\ initially

	//---------------------------------------------------------------

	
	
	
	// >>>DEBUG Added for viewing this queue in the IAR workbench IDE.
	vQueueAddToRegistry( usbh_pmgr_event, "USB_PMGR_EVENT" );
	
	
	
	
	
	
	
	

	//  Test whether the internal uSD memory card is there -- update "drive ready" status
	eeUpdateSdMemoryCardStatus();

	if ((Results[11] == 16) || (Results[12] == 16))
	{
		// Card has been removed or is partially ejected
		// Put up a message!
		gSDCardEjected = TRUE;
	}
	else
	{
		gSDCardEjected = FALSE;
	}

  	// open the EEprom and the Activity files for reading and writing
  	// Status args will be zero if file open or creation was successful
  	// EEFileStatus = OpenEEPromFile();
  	// LogFileStatus = OpenActivityLogFile();

//  	wdogReloadWatchdogTimer();   //  Restart a fresh watchdog timeout period before this loop
	eeOpenOrCreateEepromAndActivityFiles();

	// >>> For start up micro sd files are open and ready to use.
	// >>> Still need to handle exceptions.

	legacyMain();


}
