/***************************************************************************
 *
 *            Copyright (c) 2006-2016 by HCC Embedded
 *
 * This software is copyrighted by and is the sole property of
 * HCC.  All rights, title, ownership, or other interests
 * in the software remain the property of HCC.  This
 * software may only be used in accordance with the corresponding
 * license agreement.  Any unauthorized use, duplication, transmission,
 * distribution, or disclosure of this software is expressly forbidden.
 *
 * This Copyright notice may not be removed or modified without prior
 * written consent of HCC.
 *
 * HCC reserves the right to modify this software without notice.
 *
 * HCC Embedded
 * Budapest 1133
 * Vaci ut 76
 * Hungary
 *
 * Tel:  +36 (1) 450 1302
 * Fax:  +36 (1) 450 1303
 * http: www.hcc-embedded.com
 * email: info@hcc-embedded.com
 *
 ***************************************************************************/
#include <stddef.h>
#include <stdint.h>
#include "../../../psp/include/psp_string.h"
#include "../../../psp/include/psp_endianness.h"
#include "../../../oal/oal_mutex.h"
#include "../../../oal/oal_task.h"
#include "../../../api/api_scsi.h"
#include "scsi_com.h"

#include "../../../version/ver_usbh_mst.h"
#if VER_USBH_MST_MAJOR != 3 || VER_USBH_MST_MINOR != 7
 #error Incompatible USBH_MST version number!
#endif

#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2
 #error Incompatible OAL version number!
#endif

#include "../../../version/ver_psp_endianness.h"
#if VER_PSP_ENDIANNESS_MAJOR != 1
 #error Incompatible PSP_ENDIANNESS version number!
#endif

#include "../../../version/ver_psp_string.h"
#if VER_PSP_STRING_MAJOR != 1
 #error Incompatible PSP_STRING version number!
#endif


/******************************************************************************
 Macro definitions
 *****************************************************************************/

/* Mandatory requests for all usb mass-storage devices. */
#define SCSI_CMD_INQUIRY          0x12u
#define SCSI_CMD_REQUEST_SENSE    0x03u
#define SCSI_CMD_SEND_DIAGNOSTIC  0x1du
#define SCSI_CMD_TEST_UNIT_READY  0x00u

/* Requests for direct access devices. */
#define SCSI_CMD_READ_10          0x28u
#define SCSI_CMD_READ_CAPACITY    0x25u
#define SCSI_CMD_WRITE_10         0x2au
#define SCSI_CMD_MODE_SENSE       0x5au

/* Sense keys fot direct access devices: */
#define SCSI_SK_NO_SENSE          0x00      /* no problem */
#define SCSI_SK_RECOVERED_ERROR   0x01      /* recovered error */
#define SCSI_SK_NOT_READY         0x02
#define SCSI_SK_MEDIUM_ERROR      0x03      /* unrecovered error */
#define SCSI_SK_HARDWARE_ERROR    0x04      /* unrecovered error */
#define SCSI_SK_ILLEGAL_REQUEST   0x05      /* illegal request */
#define SCSI_SK_UNIT_ATTENTION    0x06

/* Peripheral device types */
#define PDT_SBC_DIRECT            0x00
#define PDT_CDROM                 0x05
#define PDT_OPTICAL               0x07
#define PDT_RBC_DIRECT            0x09

/* Removable Media Bit Byte position and mask */
#define SCSI_INQUIRY_RMB_MASK     ( 1u << 7 )
#define SCSI_INQUIRY_RMB_BYTE_POS ( 1u )

#define SCSI_SENSE_NONE           0x000000
#define SCSI_SENSE_NOT_PRESENT    0x023a00
#define SCSI_SENSE_MEDIA_CHANGED  0x062800
#define SCSI_SENSE_WRITE_PROTECT  0x072700

#define GET_SENSE_CODE( key, asc, ascq ) ( ( ( (uint32_t)key ) << 16 ) | ( ( (uint32_t)asc ) << 8 ) | ( (uint32_t)ascq ) )

#define LUN_ID_INVALID            (uint16_t)-1
#define LUN_ID_INVALID_UNCHECKED  (uint16_t)-2

#define SET_LUNID( dev, lun ) (uint16_t)( ( (uint16_t)dev << 8 ) | lun )

#define GET_DEV( v )          ( (uint8_t)( v >> 8 ) )
#define GET_LUN( v )          ( (uint8_t)( v & 0xff ) )


/******************************************************************************
 Local variables
 *****************************************************************************/
typedef struct
{
  const t_scsi_com  * com;
  t_scsi_com_unit_id  com_uid;
  uint8_t             nlun;
  t_lun_info          lun[SCSI_MAX_LUN];
#if OAL_TASK_POLL_MODE == 0
  oal_mutex_t         mutex;
#endif
} t_scsi_dsc;

typedef struct
{
  int  state;
  int  pstate;
} t_lun_state;

static t_scsi_dsc          scsi_dsc[SCSI_MAX_UNITS];                 /* SCSI descriptor */
static uint16_t            lun_id[SCSI_MAX_UNITS * SCSI_MAX_LUN];    /* unit identification */
static t_lun_state         lun_state[SCSI_MAX_UNITS * SCSI_MAX_LUN]; /* LUN state */
static t_state_change_fn * state_change_cb;                          /* state change cb */


/******************************************************************************
 Function pre-definitions
 *****************************************************************************/
static int scsi_inquiry ( t_scsi_dsc * dsc, uint8_t lun );
static int scsi_test_unit_ready ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun );
static int scsi_read_capacity ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun );
static int scsi_request_sense ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun );


/******************************************************************************
 Function declaration
 *****************************************************************************/


/******************************************************************************
 scsi_open_device

 Description:
   Add a new SCSI device. All logical units of the device will be initialized
   too.
 *****************************************************************************/
t_scsi_hdl scsi_open_device ( uint8_t nlun, const t_scsi_com * com, t_scsi_com_unit_id com_uid )
{
  t_scsi_dsc * dsc;
  uint8_t      i, j;
  uint8_t      dev;
  int          rc, frc;
  t_scsi_hdl   scsi_hdl;

  dsc = NULL;
  rc = SCSI_ERR_UNIT;
  scsi_hdl = NULL;
  for ( dev = 0 ; dev < SCSI_MAX_UNITS && scsi_dsc[dev].com ; dev++ )
  {
  }

  if ( dev < SCSI_MAX_UNITS )
  {
    dsc = scsi_dsc + dev;
    dsc->com = com;                   /* save interface */
    dsc->com_uid = com_uid;           /* save device handle */
    dsc->nlun = nlun;                 /* save no. logical units */

    for ( i = 0 ; i < SCSI_MAX_LUN ; i++ )
    {
      psp_memset( &dsc->lun[i], 0, sizeof( t_lun_info ) );    /* reset LUN variables */
    }

    oal_task_sleep( 1 );                                  /* delay 1ms - make sure 1st command goes in the next frame */
    if ( nlun > SCSI_MAX_LUN )
    {
      nlun = SCSI_MAX_LUN;
    }

#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_get( &dsc->mutex );
#endif
    for ( i = 0 ; i < nlun ; i++ )
    {
      frc = scsi_inquiry( dsc, i );
      if ( frc == SCSI_SUCCESS )
      {
        for ( j = 0 ; j < SCSI_MAX_UNITS * SCSI_MAX_LUN && lun_id[j] != LUN_ID_INVALID && lun_id[j] != LUN_ID_INVALID_UNCHECKED ; j++ )
        {
        }

        if ( j < SCSI_MAX_UNITS * SCSI_MAX_LUN )
        {
          uint8_t  state;

          state = SCSI_ST_CONNECTED;
          lun_id[j] = SET_LUNID( dev, i );                   /* set dev/lun identification */
          lun_state[j].state = SCSI_ST_DISCONNECTED;
          if ( state_change_cb )
          {
            state_change_cb( j, state );
          }

          rc = SCSI_SUCCESS;
        }
      }
      else if ( frc != SCSI_ERR_NOT_SUPPORTED )
      {
        rc = SCSI_ERR_UNIT;
        break;
      }
    }

#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_put( &dsc->mutex );
#endif
  }

  if ( rc == SCSI_SUCCESS )
  {
    scsi_hdl = dsc;
  }
  else if ( dsc )
  {
    dsc->com = NULL;
  }

  return scsi_hdl;
} /* scsi_open_device */


/******************************************************************************
 scsi_close_device

 Description:
   Remove an SCSI device.
 *****************************************************************************/
int scsi_close_device ( t_scsi_hdl hdl )
{
  uint8_t  i;
  uint8_t  dev;

  dev = (uint8_t)( (t_scsi_dsc *)hdl - scsi_dsc );
#if OAL_TASK_POLL_MODE == 0
  (void)oal_mutex_get( &scsi_dsc[dev].mutex );
#endif
  for ( i = 0 ; i < SCSI_MAX_UNITS * SCSI_MAX_LUN ; i++ )
  {                         /* set all LUN ID-s belonging to this device to invalid */
    if ( GET_DEV( lun_id[i] ) == dev )
    {
      lun_state[i].state = SCSI_ST_DISCONNECTED;
      lun_id[i] = LUN_ID_INVALID_UNCHECKED;
      if ( state_change_cb )
      {
        state_change_cb( i, SCSI_ST_DISCONNECTED );
      }
    }
  }

  scsi_dsc[dev].com = NULL;
#if OAL_TASK_POLL_MODE == 0
  (void)oal_mutex_put( &scsi_dsc[dev].mutex );
#endif

  return 0;
} /* scsi_close_device */


/******************************************************************************
 scsi_inquiry

 Description:
   Issue inquiry command on the communication channel, and set LUN status
   to reflect reported values.
 *****************************************************************************/
static int scsi_inquiry ( t_scsi_dsc * dsc, uint8_t lun )
{
  int      err;
  int      rc = SCSI_SUCCESS;
  uint8_t  cmd[6];
  uint8_t  resp[36];

  /* Build SCSI command block */
  cmd[0] = SCSI_CMD_INQUIRY;
  cmd[1] = (uint8_t)( lun << 5 );
  cmd[2] = 0;                 /* page code is allways 0 (because EVPD=0) */
  cmd[3] = 0;                 /* reserved */
  cmd[4] = 36;                /* allocationlength is 36 */
  cmd[5] = 0;                 /* Control (flag=0, link=0) */

  /* Start transfer. */
  err = dsc->com->transfer( dsc->com_uid, lun, DIR_IN, cmd, 6, resp, 36 );
  if ( ( err != ERR_IO_CHECK ) && ( err != ERR_IO_REMOVED ) )
  {
    /* Only process PDT field, and identification strings. */
    psp_memcpy( dsc->lun[lun].vendor, resp + 8, 8 );
    psp_memcpy( dsc->lun[lun].prod_id, resp + 16, 16 );
    psp_memcpy( dsc->lun[lun].rev, resp + 32, 4 );

    if ( ( resp[SCSI_INQUIRY_RMB_BYTE_POS] & SCSI_INQUIRY_RMB_MASK ) != 0u )
    {
      dsc->lun[lun].b_removable = TRUE;   /* removable medium */
    }
    else
    {
      dsc->lun[lun].b_removable = FALSE;  /* non-removable medium */
    }
  }
  else
  {
    rc = SCSI_ERR_TRANSFER;
  }

  return rc;
} /* scsi_inquiry */


/******************************************************************************
 scsi_read_capacity

 Description:
   Issue read_capacity request to the specified LUN.
 *****************************************************************************/
static int scsi_read_capacity ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun )
{
  int      err;
  int      retry = 0;
  int      rc = SCSI_SUCCESS;
  uint8_t  cmd[10];
  uint8_t  resp[8];

  dsc->lun[lun].no_of_sectors = 0;
  dsc->lun[lun].sector_size = 0;

  /* Build SCSI command block. */
  cmd[0] = SCSI_CMD_READ_CAPACITY;
  cmd[1] = (uint8_t)( lun << 5 );
  cmd[2] = 0;
  cmd[3] = 0;
  cmd[4] = 0;
  cmd[5] = 0;     /* LBA=0 (because PMI=0) */
  cmd[6] = 0;
  cmd[7] = 0;     /* reserved */
  cmd[8] = 0;     /* PMI =0 */
  cmd[9] = 0;     /* Control (flag=0, link=0) */

  /* Send command block. */
  for ( ; ; )
  {
    err = dsc->com->transfer( dsc->com_uid, lun, DIR_IN, cmd, 10, resp, 8 );
    if ( err )
    {
      if ( err == ERR_IO_CHECK ) /* Request status from device. */
      {
        if ( scsi_request_sense( unit, dsc, lun ) == SCSI_SUCCESS )
        {
          if ( ++retry <= RETRY_COUNT )
          {
            oal_task_sleep( RETRY_WAIT_MS );  /* retry */
            continue;
          }
        }
      }

      rc = SCSI_ERR_TRANSFER;
    }

    break;
  }

  if ( rc == SCSI_SUCCESS )
  {
    /* Process returned data. */
    dsc->lun[lun].no_of_sectors = PSP_RD_BE32( resp ) + 1u;
    dsc->lun[lun].sector_size = PSP_RD_BE32( resp + 4 );
  }

  return rc;
} /* scsi_read_capacity */


/******************************************************************************
 scsi_mode_sense

 Description:
   Get MODE Sense parameters, currently only page 0 supported
 *****************************************************************************/
static int scsi_mode_sense ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun, uint8_t page )
{
  int      err;
  int      rc = SCSI_SUCCESS;
  uint8_t  cmd[10];
  uint8_t  resp[8];

  if ( page == 0 )
  {
    /* Build SCSI command block. */
    cmd[0] = SCSI_CMD_MODE_SENSE;
    cmd[1] = (uint8_t)( lun << 5 );
    cmd[2] = page;
    cmd[3] = 0;
    cmd[4] = 0;
    cmd[5] = 0;
    cmd[6] = 0;
    cmd[7] = 0;
    cmd[8] = 8;
    cmd[9] = 0;

    /* Send command block. */
    err = dsc->com->transfer( dsc->com_uid, lun, DIR_IN, cmd, 10, resp, 8 );

    if ( ( err == ERR_IO_NOT_SUPP ) || ( err == ERR_IO_CHECK ) )
    {
      rc = SCSI_ERR_NOT_SUPPORTED;
    }
    else
    {
      if ( ( err == ERR_IO_NONE ) && ( PSP_RD_BE16( resp ) == 6 ) )
      {
        if ( resp[3] & 0x80 )
        {
          lun_state[unit].state |= SCSI_ST_WRPROTECT;
        }
      }
      else if ( err == ERR_IO_REMOVED )
      {
        rc = SCSI_ERR_UNIT;
      }
    }
  }
  else
  {
    rc = SCSI_ERR_NOT_SUPPORTED;
  }

  return rc;
} /* scsi_mode_sense */


/******************************************************************************
 scsi_test_unit_ready

 Description:
   Query the status of the device (see if it is ready to answer the next
   request).
 *****************************************************************************/
static int scsi_test_unit_ready ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun )
{
  uint8_t  cmd[6];
  int      err;
  int      retry = 0;
  int      rc = SCSI_SUCCESS;

  /* Build SCSI command block. */
  cmd[0] = SCSI_CMD_TEST_UNIT_READY;
  cmd[1] = (uint8_t)( lun << 5 );
  cmd[2] = 0;
  cmd[3] = 0;
  cmd[4] = 0;     /* reserved */
  cmd[5] = 0;     /* Control (flag=0, link=0) */

  for ( ; ; )
  {
    err = dsc->com->transfer( dsc->com_uid, lun, DIR_NONE, &cmd[0], 6, NULL, 0 );
    if ( err != ERR_IO_NONE )
    {
      if ( ( err == ERR_IO_NOT_SUPP ) || ( err == ERR_IO_CHECK ) ) /* Request status from device. */
      {
        if ( scsi_request_sense( unit, dsc, lun ) == SCSI_SUCCESS )
        {
          /* Retry only in case the medium does support Test Unit Ready  */
          /* command but it is not ready yet.                            */
          if ( err == ERR_IO_CHECK )
          {
            if ( ++retry <= RETRY_COUNT )
            {
              oal_task_sleep( RETRY_WAIT_MS );  /* retry */
              continue;
            }
          }
          else
          {
            /* At this point we know that Test Unit Ready Command is not     */
            /* supported by the medium, thus we will not retry to issue it.  */
            /* This is acceptable in the following cases:                    */
            /*  - SCSI_SUPPORT_REMOVABLE_DEVICE is disabled                  */
            /*  - SCSI_SUPPORT_REMOVABLE_DEVICE is enabled but the medium is */
            /*    non removable (a removable medium must always support Test)*/
            /*    Unit Ready).                                               */
#if ( SCSI_SUPPORT_REMOVABLE_DEVICE != 0 )
            if ( dsc->lun[lun].b_removable == FALSE )
#endif
            {
              err = ERR_IO_NONE;
            }
          }
        }
      }

      if ( err != ERR_IO_NONE )
      {
        rc = SCSI_ERR_TRANSFER;
      }
    }

    /* Test usnit ready succeeded when LUN in disconnected state */
    if ( ( err == ERR_IO_NONE ) && ( lun_state[unit].state == SCSI_ST_DISCONNECTED ) )
    {
      lun_state[unit].state = SCSI_ST_CONNECTED;  /* state must be set to Connected */

      if ( lun_state[unit].pstate == SCSI_ST_CONNECTED )
      {
        /* previously reported state is Connected --> set Changed */
        lun_state[unit].state |= SCSI_ST_CHANGED;
      }
    }

    break;
  }

  return rc;
} /* scsi_test_unit_ready */


/******************************************************************************
 scsi_request_sense

 Description:
   Get detailed error information from device.
 *****************************************************************************/
static int scsi_request_sense ( uint8_t unit, t_scsi_dsc * dsc, uint8_t lun )
{
  int       err;
  int       rc = SCSI_SUCCESS;
  int       n;
  uint32_t  sense_code, psense_code;
  uint8_t   cmd[6];
  uint8_t   resp[18];

  psense_code = (uint32_t)-1;
  for ( n = 0 ; rc == SCSI_SUCCESS ; n++ )    /* repeat while new sense codes available */
  {
    /* Build SCSI command block. */
    cmd[0] = SCSI_CMD_REQUEST_SENSE;
    cmd[1] = (uint8_t)( lun << 5 );
    cmd[2] = 0;
    cmd[3] = 0;               /* reserved */
    cmd[4] = 18;              /* Allocation length (only read basic info)*/
    cmd[5] = 0;               /* Control (flag=0, link=0) */

    /* Send command block. */
    err = dsc->com->transfer( dsc->com_uid, lun, DIR_IN, cmd, 6, resp, 18 );
    if ( ( err != ERR_IO_CHECK ) && ( err != ERR_IO_REMOVED ) )
    {
      sense_code = GET_SENSE_CODE( resp[2], resp[12], resp[13] );
      if ( sense_code != psense_code )  /* if previous sense code is different than the current one */
      {
        if ( sense_code || !n )       /* if no sense and first iteration */
        {
          int  state = SCSI_ST_CONNECTED;
          if ( sense_code == SCSI_SENSE_NOT_PRESENT )
          {
            state = SCSI_ST_DISCONNECTED;
          }
          else if ( sense_code == SCSI_SENSE_MEDIA_CHANGED )
          {
            state |= SCSI_ST_CHANGED;
          }
          else if ( sense_code == SCSI_SENSE_WRITE_PROTECT )
          {
            state |= SCSI_ST_WRPROTECT;
          }

          if ( state )                /* if connected state */
          {
            /* set changed flag if previous state was connected and current state is disconnected */
            if ( ( lun_state[unit].state == SCSI_ST_DISCONNECTED ) && lun_state[unit].pstate )
            {
              state |= SCSI_ST_CHANGED;
            }

            if ( state & SCSI_ST_CHANGED )
            {
              lun_state[unit].state = state;
            }
            else
            {
              lun_state[unit].state |= state;                           /* if not changed then add new flag - WP */
            }
          }
          else
          {
            lun_state[unit].state = SCSI_ST_DISCONNECTED; /* set disconnected state */
          }
        }

        if ( sense_code == 0 )
        {
          break;
        }
      }
      else
      {
        break;
      }

      psense_code = sense_code;
    }
    else
    {
      rc = SCSI_ERR_TRANSFER;
    }
  }

  return rc;
} /* scsi_request_sense */


/******************************************************************************
 scsi_raw

 Description:
   Send a raw read/write command
 *****************************************************************************/
static int scsi_raw ( uint8_t unit
                     , uint8_t dir
                     , uint8_t * p_cmd
                     , uint8_t cmd_len
                     , uint8_t * p_buf
                     , uint32_t buf_len )
{
  uint16_t     id = lun_id[unit];
  t_scsi_dsc * dsc;
  uint8_t      lun;
  int          err;
  int          rc = SCSI_SUCCESS;

  if ( ( id != LUN_ID_INVALID ) && ( id != LUN_ID_INVALID_UNCHECKED ) )
  {
    dsc = scsi_dsc + GET_DEV( id );
    lun = GET_LUN( id );
#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_get( &dsc->mutex );
#endif
    if ( dsc->com )
    {
      err = dsc->com->transfer( dsc->com_uid, lun, dir, p_cmd, cmd_len, p_buf, buf_len );
      if ( err )
      {
        rc = SCSI_ERR_TRANSFER;
      }
    }
    else
    {
      rc = SCSI_ERR_UNIT;
    }

#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_put( &dsc->mutex );
#endif
  }
  else
  {
    rc = SCSI_ERR_UNIT;
  }

  return rc;
} /* scsi_raw */


/******************************************************************************
 scsi_raw_read

 Description:
   Send a raw read command
 *****************************************************************************/
int scsi_raw_read ( uint8_t unit, uint8_t * p_cmd, uint8_t cmd_len, uint8_t * p_buf, uint32_t buf_len )
{
  return scsi_raw( unit, DIR_IN, p_cmd, cmd_len, p_buf, buf_len );
}


/******************************************************************************
 scsi_raw_write

 Description:
   Send a raw write command
 *****************************************************************************/
int scsi_raw_write ( uint8_t unit, uint8_t * p_cmd, uint8_t cmd_len, uint8_t * p_buf, uint32_t buf_len )
{
  return scsi_raw( unit, DIR_OUT, p_cmd, cmd_len, p_buf, buf_len );
}


/******************************************************************************
 scsi_read

 Description:
   Read block(s) to memory.
 *****************************************************************************/
int scsi_read ( uint8_t unit, uint32_t lba, uint32_t cnt, void * buffer )
{
  uint16_t     id = lun_id[unit];
  t_scsi_dsc * dsc;
  uint8_t    * tr_buf;
  uint32_t     tr_length;
  uint32_t     acnt;
  uint8_t      lun;
  uint8_t      cmd_length;
  uint8_t      cmd[10];
  int          err;
  int          retry;
  int          rc = SCSI_SUCCESS;

  if ( ( id != LUN_ID_INVALID ) && ( id != LUN_ID_INVALID_UNCHECKED ) )
  {
    dsc = scsi_dsc + GET_DEV( id );
    lun = GET_LUN( id );
#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_get( &dsc->mutex );
#endif
    if ( dsc->com )
    {
      if ( ( lun_state[unit].state & ( SCSI_ST_CONNECTED | SCSI_ST_CHANGED ) ) == SCSI_ST_CONNECTED )
      {
        if ( ( lba < dsc->lun[lun].no_of_sectors ) && ( ( lba + cnt ) <= dsc->lun[lun].no_of_sectors ) )
        {
          tr_buf = (uint8_t *)buffer;

          /* Build SCSI command block. */
          cmd_length = 10;
          cmd[0] = SCSI_CMD_READ_10;
          cmd[1] = (uint8_t)( lun << 5 );
          cmd[6] = 0; /* reserved */
          cmd[9] = 0; /* Control (flag=0, link=0) */

          while ( ( cnt > 0 ) && ( rc == SCSI_SUCCESS ) )
          {
            acnt = cnt;
            if ( acnt > 0xffff )
            {
              acnt = 0xffff;
            }

            tr_length = acnt * dsc->lun[lun].sector_size;

            PSP_WR_BE32( cmd + 2, lba )
            ;
            PSP_WR_BE16( cmd + 7, acnt )
            ;

            retry = 0;
            for ( ; ; )
            {
              err = dsc->com->transfer( dsc->com_uid, lun, DIR_IN, cmd, cmd_length, tr_buf, tr_length );
              if ( err == ERR_IO_NONE )
              {
                cnt -= acnt;
                tr_buf += tr_length;
                lba += acnt;
              }
              else
              {
                if ( err == ERR_IO_CHECK ) /* Request status from device. */
                {
                  rc = scsi_request_sense( unit, dsc, lun );
                  if ( rc == SCSI_SUCCESS )
                  {
                    if ( ++retry <= RETRY_COUNT )
                    {
                      oal_task_sleep( RETRY_WAIT_MS );  /* retry */
                      continue;
                    }
                  }
                }

                rc = SCSI_ERR_TRANSFER;
              }

              break;
            }
          }
        }
        else
        {
          rc = SCSI_ERR_TRANSFER;
        }
      }
      else
      {
        rc = SCSI_ERR_UNIT;
      }
    }
    else
    {
      rc = SCSI_ERR_UNIT;
    }

#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_put( &dsc->mutex );
#endif
  }
  else
  {
    rc = SCSI_ERR_UNIT;
  }

  return rc;
} /* scsi_read */



/******************************************************************************
 scsi_write

 Description:
   Write block(s) to media.
 *****************************************************************************/
int scsi_write ( uint8_t unit, uint32_t lba, uint32_t cnt, void * buffer )
{
  uint16_t     id = lun_id[unit];
  t_scsi_dsc * dsc;
  uint8_t    * tr_buf;
  uint32_t     tr_length;
  uint32_t     acnt;
  uint8_t      lun;
  uint8_t      cmd_length;
  uint8_t      cmd[10];
  int          err;
  int          retry;
  int          rc = SCSI_SUCCESS;

  if ( ( id != LUN_ID_INVALID ) && ( id != LUN_ID_INVALID_UNCHECKED ) )
  {
    dsc = scsi_dsc + GET_DEV( id );
    lun = GET_LUN( id );
#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_get( &dsc->mutex );
#endif
    if ( dsc->com )
    {
      if ( ( lun_state[unit].state & ( SCSI_ST_CONNECTED | SCSI_ST_WRPROTECT | SCSI_ST_CHANGED ) ) == SCSI_ST_CONNECTED )
      {
        if ( ( lba < dsc->lun[lun].no_of_sectors ) && ( ( lba + cnt ) <= dsc->lun[lun].no_of_sectors ) )
        {
          tr_buf = (uint8_t *)buffer;

          /* Build SCSI command block. */
          cmd_length = 10;
          cmd[0] = SCSI_CMD_WRITE_10;
          cmd[1] = (uint8_t)( lun << 5 );
          cmd[6] = 0; /* reserved */
          cmd[9] = 0; /* Control (flag=0, link=0) */

          while ( ( cnt > 0 ) && ( rc == SCSI_SUCCESS ) )
          {
            acnt = cnt;
            if ( acnt > 0xffff )
            {
              acnt = 0xffff;
            }

            tr_length = acnt * dsc->lun[lun].sector_size;

            PSP_WR_BE32( cmd + 2, lba )
            ;
            PSP_WR_BE16( cmd + 7, acnt )
            ;

            retry = 0;
            for ( ; ; )
            {
              err = dsc->com->transfer( dsc->com_uid, lun, DIR_OUT, cmd, cmd_length, tr_buf, tr_length );
              if ( err == ERR_IO_NONE )
              {
                cnt -= acnt;
                tr_buf += tr_length;
                lba += acnt;
              }
              else
              {
                if ( err == ERR_IO_CHECK ) /* Request status from device. */
                {
                  rc = scsi_request_sense( unit, dsc, lun );
                  if ( rc == SCSI_SUCCESS )
                  {
                    if ( ( ( lun_state[unit].state & SCSI_ST_WRPROTECT ) == 0u )
                        && ( ++retry <= RETRY_COUNT ) )
                    {
                      oal_task_sleep( RETRY_WAIT_MS );  /* retry */
                      continue;
                    }
                  }
                }

                rc = SCSI_ERR_TRANSFER;
              }

              break;
            }
          }
        }
        else
        {
          rc = SCSI_ERR_TRANSFER;
        }
      }
      else
      {
        rc = SCSI_ERR_UNIT;
      }
    }
    else
    {
      rc = SCSI_ERR_UNIT;
    }

#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_put( &dsc->mutex );
#endif
  }
  else
  {
    rc = SCSI_ERR_UNIT;
  }

  return rc;
} /* scsi_write */


/******************************************************************************
 scsi_get_unit_state

 Description:
   Check device status.
 *****************************************************************************/
int scsi_get_unit_state ( uint8_t unit )
{
  uint16_t  id = lun_id[unit];
  int       state = SCSI_ST_DISCONNECTED;

  if ( id != LUN_ID_INVALID )
  {
    if ( id == LUN_ID_INVALID_UNCHECKED )
    {
      /* set disconnected state for the previous state to avoid setting changed flag if unit state has been checked
         between disconnect and connect */
      lun_state[unit].pstate = SCSI_ST_DISCONNECTED;
      lun_id[unit] = LUN_ID_INVALID;
    }
    else
    {
      int          rc;
      t_scsi_dsc * dsc;
      uint8_t      lun;

      dsc = scsi_dsc + GET_DEV( id );
      lun = GET_LUN( id );

#if OAL_TASK_POLL_MODE == 0
      (void)oal_mutex_get( &dsc->mutex );
#endif

      if ( dsc->com )
      {
#if ( SCSI_SUPPORT_REMOVABLE_DEVICE != 0 )

        rc = SCSI_SUCCESS;

        /* Test Unit Ready is to be performed continously only for removable */
        /* mediums. For non removable mediums it is only necessary once after*/
        /* connection. */
        if ( ( dsc->lun[lun].b_removable == TRUE ) || ( lun_state[unit].state != SCSI_ST_CONNECTED ) )
        {
          rc = scsi_test_unit_ready( unit, dsc, lun );
        }

        if ( rc == SCSI_SUCCESS )
        {
          if ( ( lun_state[unit].state & SCSI_ST_CHANGED ) || ( ( lun_state[unit].pstate == SCSI_ST_DISCONNECTED ) && lun_state[unit].state ) )
          {
            rc = scsi_read_capacity( unit, dsc, lun );
            if ( rc == SCSI_SUCCESS )
            {
              rc = scsi_mode_sense( unit, dsc, lun, 0 );
            }
          }
        }

        /* Mode Sense is not a mandatory command --> rc == SCSI_ERR_NOT_SUPPORTED is allowed here */
        if ( ( rc != SCSI_SUCCESS ) && ( rc != SCSI_ERR_NOT_SUPPORTED ) )
        {
          lun_state[unit].state = SCSI_ST_DISCONNECTED;
        }

        state = lun_state[unit].state;
        lun_state[unit].state &= ~( SCSI_ST_CHANGED );
        lun_state[unit].pstate = lun_state[unit].state;
#else   /* if ( SCSI_SUPPORT_REMOVABLE_DEVICE != 0 ) */
        {
          uint8_t  st;

          st = dsc->com->state( dsc->com_uid );
          if ( st & SCSI_ST_CONNECTED )
          {
            if ( lun_state[unit].state == SCSI_ST_DISCONNECTED )
            {
              rc = scsi_test_unit_ready( unit, dsc, lun );
              if ( rc == SCSI_SUCCESS )
              {
                rc = scsi_read_capacity( unit, dsc, lun );
                if ( rc == SCSI_SUCCESS )
                {
                  rc = scsi_mode_sense( unit, dsc, lun, 0 );
                }
              }

              /* Mode Sense is not a mandatory command --> rc == SCSI_ERR_NOT_SUPPORTED is allowed here */
              if ( ( rc != SCSI_SUCCESS ) && ( rc != SCSI_ERR_NOT_SUPPORTED ) )
              {
                lun_state[unit].state = SCSI_ST_DISCONNECTED;
              }
            }

            state = lun_state[unit].state;
            lun_state[unit].state &= ~( SCSI_ST_CHANGED );
            lun_state[unit].pstate = lun_state[unit].state;
          }
        }
#endif  /* if ( SCSI_SUPPORT_REMOVABLE_DEVICE != 0 ) */
      }

#if OAL_TASK_POLL_MODE == 0
      (void)oal_mutex_put( &dsc->mutex );
#endif
    }
  }

  return state;
} /* scsi_get_unit_state */



/******************************************************************************
 scsi_get_com_info

 Description:
   Get information of the interface running on a specified unit.

 Input: unit - unit ID
 Output: name - name of the interface
         com_uid - unit ID of the communication interface (it can happen that
                   there are multiple LUN-s on one SCSI device)
 Return: SCSI_*
 *****************************************************************************/
int scsi_get_com_info ( uint8_t unit, char * * name, t_scsi_com_unit_id * com_uid )
{
  uint16_t     id = lun_id[unit];
  t_scsi_dsc * dsc;
  int          rc = SCSI_ERR_UNIT;

  if ( ( id != LUN_ID_INVALID ) && ( id != LUN_ID_INVALID_UNCHECKED ) )
  {
    dsc = scsi_dsc + GET_DEV( id );
#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_get( &dsc->mutex );
#endif
    *name = dsc->com->name;
    *com_uid = dsc->com_uid;
#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_put( &dsc->mutex );
#endif
    rc = SCSI_SUCCESS;
  }

  return rc;
} /* scsi_get_com_info */


/******************************************************************************
 scsi_get_lun_info

 Description:
   Get LUN information

 Input: unit - unit ID
 Output: lun_info - where to put LUN information
 Return: SCSI_*
*****************************************************************************/
int scsi_get_lun_info ( uint8_t unit, t_lun_info * lun_info )
{
  uint16_t     id = lun_id[unit];
  t_scsi_dsc * dsc;
  uint8_t      lun;
  int          rc = SCSI_ERR_UNIT;

  if ( ( id != LUN_ID_INVALID ) && ( id != LUN_ID_INVALID_UNCHECKED ) )
  {
    dsc = scsi_dsc + GET_DEV( id );
    lun = GET_LUN( id );
#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_get( &dsc->mutex );
#endif
    if ( dsc->com )
    {
      if ( scsi_test_unit_ready( unit, dsc, lun ) == 0 )
      {
        psp_memcpy( lun_info, &dsc->lun[lun], sizeof( t_lun_info ) );
      }
    }

#if OAL_TASK_POLL_MODE == 0
    (void)oal_mutex_put( &dsc->mutex );
#endif
    rc = SCSI_SUCCESS;
  }

  return rc;
} /* scsi_get_lun_info */


/******************************************************************************
 scsi_register_cb

 Regsiter callback function(s) required

 Input: cs - pointer to check state callback function
 *****************************************************************************/
void scsi_register_cb ( t_state_change_fn * sc_cb )
{
  state_change_cb = sc_cb;
}


/******************************************************************************
 scsi_init

 Description:
   Inicializes the SCSI layer. Shall be called once before any other SCSI
   function.
 *****************************************************************************/
int scsi_init ( void )
{
  int  rc = SCSI_SUCCESS;

  psp_memset( &scsi_dsc, 0, sizeof( scsi_dsc ) );     /* reset descriptor area */
  psp_memset( lun_id, 0xff, sizeof( lun_id ) );       /* set lun_id-s to invalid */
  psp_memset( lun_state, 0, sizeof( lun_state ) );    /* clear lun_state */
  state_change_cb = NULL;
#if OAL_TASK_POLL_MODE == 0
  {
    unsigned int  i, j;

    for ( i = 0 ; i < SCSI_MAX_UNITS ; i++ )
    {
      if ( oal_mutex_create( &scsi_dsc[i].mutex ) != OAL_SUCCESS )
      {
        rc = SCSI_ERR_RESOURCE;
        break;
      }
    }

    if ( i < SCSI_MAX_UNITS )
    {
      for ( j = 0 ; j < i ; j++ )
      {
        (void)oal_mutex_delete( &scsi_dsc[j].mutex );
      }
    }
  }
#endif /* if OAL_TASK_POLL_MODE == 0 */

  return rc;
} /* scsi_init */


/******************************************************************************
 scsi_start

 Description:
   Start the SCSI layer.
 *****************************************************************************/
int scsi_start ( void )
{
  /* currently does nothing - present for compatibility reasons */
  return SCSI_SUCCESS;
}


/******************************************************************************
 scsi_stop

 Description:
   Stop the SCSI layer.
 *****************************************************************************/
int scsi_stop ( void )
{
  /* currently does nothing - present for compatibility reasons */
  return SCSI_SUCCESS;
}


/******************************************************************************
 scsi_delete

 Description:
   Deletes the SCSI layer.
 *****************************************************************************/
int scsi_delete ( void )
{
  int  rc = SCSI_SUCCESS;

  psp_memset( lun_id, 0xff, sizeof( lun_id ) );       /* set lun_id-s to invalid */
#if OAL_TASK_POLL_MODE == 0
  {
    unsigned int  i;
    for ( i = 0 ; i < SCSI_MAX_UNITS ; i++ )
    {
      if ( oal_mutex_delete( &scsi_dsc[i].mutex ) != OAL_SUCCESS )
      {
        rc = SCSI_ERR_RESOURCE;
      }
    }
  }
#endif

  return rc;
} /* scsi_delete */


