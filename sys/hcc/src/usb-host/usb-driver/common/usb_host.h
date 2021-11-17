/***************************************************************************
 *
 *            Copyright (c) 2006-2014 by HCC Embedded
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
#ifndef _USB_HOST_H
#define _USB_HOST_H


#include "../../../psp/include/psp_types.h"
#include "../../../oal/oal_task.h"
#include "../../../oal/oal_event.h"
#include "../../../util/mem/hcc_mem.h"
#include "../../../api/api_usb_host.h"
#include "../../../config/config_usb_host.h"
#include "usbh_hdl.h"
#include "usbh_desc.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* transfer timeouts */
#define USBH_WAIT_FOREVER           0               /* wait forever */
#define USBH_TIMEOUT_CONTROL_NODATA 1000            /* 1000 ms timeout for no stage data transaction */
#define USBH_TIMEOUT_CONTROL_IN     5000            /* 5000 ms timeout for IN transaction */
#define USBH_TIMEOUT_CONTROL_OUT    5000            /* 5000 ms timeout for OUT transaction */
#define USBH_TIMEOUT_BULK           5000            /* 5000 ms timeout for bulk transaction */

/* resume recovery time */
#define USBH_SUSPEND_RESUME_WAIT    50              /* time to after suspend and before resume */

/* ISO related */
#define USBH_ISO_IMMEDIATE          1               /* send ISO packet immediatelly */

/* size identifier */
#define USBH_SIZE_DEFAULT           ( (uint32_t)-1 ) /* use default EP size */

/* endpoint identifiers */
#define USBH_HC_EP_HDL_INVALID      ( (uint16_t)-1 ) /* HC invalid EP value */
#define USBH_HC_EP_HDL_DEFAULT      ( (uint16_t)-2 ) /* HC default EP value */

/* transfer modes */
#define USBH_MODE_BLOCK             0
#define USBH_MODE_NON_BLOCK         1

/* toggle values */
#define USBH_TOGGLE_PRESERVE        0xff
#define USBH_TOGGLE_0               0
#define USBH_TOGGLE_1               1

/* channel types */
#define USBH_TYPE_CONTROL           0
#define USBH_TYPE_ISO               1
#define USBH_TYPE_BULK              2
#define USBH_TYPE_INT               3

/* directions */
#define USBH_DIR_ANY                0
#define USBH_DIR_SETUP              1
#define USBH_DIR_OUT                2
#define USBH_DIR_IN                 3

/* general invalid value */
#define USBH_INVALID                -1

/* suspend/resume all */
#define USBH_SUSPEND_RESUME_ALL     (uint8_t)-1


/************************ Transfer ************************/
typedef void                     t_usbh_transfer_cb_fn ( void *, int );

typedef struct _t_usbh_transfer  t_usbh_transfer;

struct _t_usbh_transfer
{
  /***** user input *****/
  t_usbh_ep_hdl           eph;        /* endpoint handle */
  uint8_t                 dir;        /* direction of the transfer (just for control EP) */
  uint8_t                 toggle;     /* toggle value */

  uint8_t               * buf;        /* buffer */
  uint32_t                size;       /* size of transfer */

  uint8_t                 iso_pcnt;   /* number of ISO packets to send using iso_psize */
  uint16_t                iso_psize;  /* ISO packet size */
  uint16_t                iso_sframe; /* ISO start frame */

  uint16_t                timeout;    /* timeout */

  t_usbh_transfer_cb_fn * cb_fn;      /* callback function */
  void                  * cb_param;   /* callback parameter */

  oal_event_t           * p_event;    /* pointer to transfer event */

  /***** user output *****/
  volatile int  rc;             /* transfer completion code */
  uint16_t    * iso_csize;      /* ISO completed sizes */
  uint32_t      csize;          /* completed size */

  /***** HC specific variables *****/
  t_usbh_unit_id  unit;         /* HC unit */
  uint16_t        hc_eph;       /* HC specific endpoint handle */
  uint32_t        hc_area[4];   /* HC can use this area for any purpose */

  /***** Management variables *****/
  uint8_t           mode;       /* USBH_MODE_... */
#if USBH_TIMEOUT_CHECK_INTERVAL
  uint8_t           stimeout;   /* indicate state of the timeout */
  uint16_t          ctimeout;   /* current timeout */
#endif
  t_usbh_transfer * tr_nuht;    /* next active transfer descriptor in the list */
  t_usbh_transfer * pd_nuht;    /* next transfer descriptor in the pending list */
  oal_task_id_t     task_id;    /* task ID for the event */
};



/*********************** HUB **********************/

typedef struct
{
  uint8_t  port;
  uint8_t  state;
} t_hub_scan_inf;


typedef int ( * t_usbh_hub_scan_fn )( t_usbh_dev_hdl dev_hdl, t_hub_scan_inf * hsi, uint8_t * hsi_cnt );
typedef int ( * t_usbh_hub_reset_fn )( t_usbh_dev_hdl dev_hdl, uint8_t port, uint8_t * speed );
typedef int ( * t_usbh_hub_fn )( t_usbh_dev_hdl dev_hdl, uint8_t port );
typedef int ( * t_usbh_hub_test_fn )( t_usbh_dev_hdl dev_hdl, uint8_t port, t_usbh_test_mode mode );

typedef struct
{
  t_usbh_hub_scan_fn   scan;    /* scan for device status change */
  t_usbh_hub_reset_fn  reset;   /* reset HUB port */
  t_usbh_hub_fn        disable; /* disable HUB port */
  t_usbh_hub_fn        suspend; /* suspend HUB port */
  t_usbh_hub_fn        resume;  /* resume HUB port */
  t_usbh_hub_test_fn   test;    /* set test mode of a HUB port */
} t_usbh_hub;



/************************ Class driver ************************/

typedef uint8_t  t_usbh_cd_ep_dsc;
#define USBH_EP_DSC( n, t, d ) ( ( ( n ) << 4 ) | ( ( t ) << 2 ) | ( d ) ) /* encode required EP */
#define USBH_EP_DSC_n( v )     ( ( ( v ) >> 4 ) & 0xfu )                   /* decode no. EPs */
#define USBH_EP_DSC_t( v )     ( ( ( v ) >> 2 ) & 0x3u )                   /* decode EP type */
#define USBH_EP_DSC_d( v )     ( ( v ) & 0x3u )                            /* decode EP direction */

typedef struct
{
  t_usbh_dev_dsc * dev;
  t_usbh_cfg_dsc * cfg;
  t_usbh_ifc_dsc * ifc;
} t_usbh_dsc_par;

typedef t_usbh_ep_hdl *( * t_usbh_cd_check_fn )( t_usbh_port_hdl port_hdl, t_usbh_dsc_par * dsc
                                                , t_usbh_ep_hdl ep0_hdl, t_usbh_dev_hdl * dev_hdl );
typedef int            ( * t_usbh_cd_connect_fn )( t_usbh_dev_hdl dev_hdl, t_usbh_ifc_hdl ifc_hdl );
typedef int            ( * t_usbh_cd_disconnect_fn )( t_usbh_dev_hdl dev_hdl );
typedef int            ( * t_usbh_cd_descriptor_fn )( t_usbh_dev_hdl dev_hdl, uint8_t * dsc );

typedef struct
{
  uint16_t                 vid;
  uint16_t                 pid;
  t_usbh_cd_check_fn       check;
  t_usbh_cd_connect_fn     connect;
  t_usbh_cd_disconnect_fn  disconnect;
  t_usbh_cd_descriptor_fn  descriptor;
  const t_usbh_cd_ep_dsc * ep_dsc;
} t_usbh_cd;



/****************** Function parameter structures ********************/

typedef struct
{
  uint8_t   daddr;
  uint8_t   ep;
  uint8_t   type;
  uint8_t   dir;
  uint16_t  psize;
  uint8_t   interval;
} t_usbh_ep_inf;


typedef struct
{
  uint8_t  dev_speed;
  uint8_t  hub_daddr;
  uint8_t  hub_port;
  uint8_t  hub_speed;
} t_usbh_ep_hub_inf;



/************************ Function prototypes ************************/

int usbh_add_cd ( const t_usbh_cd * usbh_cd );
int usbh_delete_cd ( const t_usbh_cd * usbh_cd );
t_usbh_hub_hdl usbh_add_hub ( t_usbh_ifc_hdl ifc_hdl, t_usbh_hub * hub );
int usbh_delete_hub ( t_usbh_hub_hdl hub_hdl );

int usbh_transfer ( t_usbh_transfer * uht, uint8_t mode );
int usbh_transfer_status ( t_usbh_transfer * uht );

int usbh_receive_control_b ( t_usbh_ep_hdl eph, uint8_t * setup_data, uint8_t * buffer, uint32_t length, uint32_t * rlength );
int usbh_send_control_b ( t_usbh_ep_hdl eph, uint8_t * setup_data, uint8_t * buffer, uint32_t length, uint32_t * slength );

uint8_t usbh_get_dev_state ( t_usbh_ifc_hdl ifc_hdl );
int usbh_clear_toggle ( t_usbh_ep_hdl eph );
int usbh_get_ep_inf ( t_usbh_ep_hdl eph, t_usbh_ep_inf * ep_inf );

t_hcc_mem_hdl usbh_get_mem_hdl ( t_usbh_ifc_hdl ifc_hdl );

void usbh_transfer_task ( void );


/*********************** Transfer task priority *************************/
#define USBH_TRANSFER_TASK_PRIORITY OAL_HIGHEST_PRIORITY


/********************* HCD function prototypes **********************/

void usbh_transfer_end ( t_usbh_transfer * uht );
void usbh_transfer_timeout_reset ( t_usbh_transfer * uht );



/************************ port manager event ************************/

#define USBH_PMGR_EVENT_FLAG 1
extern oal_event_t    usbh_pmgr_event;
extern oal_task_id_t  usbh_pmgr_task_id;


#ifdef __cplusplus
}
#endif

#endif /* ifndef _USB_HOST_H */

