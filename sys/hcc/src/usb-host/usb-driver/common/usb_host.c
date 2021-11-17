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
#include "../../../psp/include/psp_types.h"
#include "../../../psp/include/psp_string.h"
#include "../../../oal/oal_event.h"
#include "../../../oal/oal_mutex.h"
#include "../../../oal/oal_task.h"
#include "../../../util/mem/hcc_mem.h"
#include "../../../config/config_usb_host.h"
#include "../../../api/api_usb_host.h"
#include "usb_host.h"
#include "usbh_utils.h"
#include "usbh_hc.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2
 #error Incompatible OAL version number!
#endif
#include "../../../version/ver_hcc_mem.h"
#if VER_HCC_MEM_MAJOR != 1
 #error Incompatible HCC_MEM version number!
#endif
#include "../../../version/ver_psp_string.h"
#if VER_PSP_STRING_MAJOR != 1
 #error Incompatible PSP_STRING version number!
#endif

/********************** Task priorities **************************/
#define USBH_PMGR_TASK_PRIORITY     OAL_LOWEST_PRIORITY
#define USBH_PMGR_REQ_TASK_PRIORITY OAL_LOWEST_PRIORITY



/* retry counts */
#define RESET_REQUEST_RETRY_COUNT     3
#define ENUMERATION_RETRY_COUNT       3

/* host controller states */
#define USBH_HC_STATE_STOPPED         0
#define USBH_HC_STATE_STARTED         1

/* timeout states */
#define USBH_TIMEOUT_DISABLED         0
#define USBH_TIMEOUT_STOPPED          1
#define USBH_TIMEOUT_STARTED          2
#define USBH_TIMEOUT_RESET_REQ        3

/* remote wakeup management flags */
#define USBH_REMOTE_WKUP_SUPP         ( 1u << 7 )
#define USBH_REMOTE_WKUP_ACTIVE       ( 1u << 0 )

/* PMGR request event */
#define USBH_PMGR_REQ_EVENT_FLAG      1
#define USBH_PMGR_REQ_SCAN_EVENT_FLAG 2

/* HC request */
#define USBH_HC_REQ_STOP              1

/* port request */
#define USBH_PORT_REQ_REENUM          1
#define USBH_PORT_REQ_SUSPEND         2
#define USBH_PORT_REQ_SUSPEND_RWKUP   3
#define USBH_PORT_REQ_RESUME          4

/* step direction for _usbh_find_all_ports() */
#define USBH_STEP_UP                  1
#define USBH_STEP_DOWN                2


/*
** HUB descriptor
*/
typedef struct
{
  t_usbh_ifc_hdl  ifc_hdl;      /* interface handle */
  t_usbh_hub    * hub;          /* pointer to the HUB functions */
} t_hub_dsc;


/*
** Mounted interface descriptor
*/
typedef struct
{
  uint8_t         state;        /* state */
  t_usbh_cd     * cd_dsc;       /* class driver descriptor */
  t_usbh_dev_hdl  dev_hdl;      /* class driver specific device handle */
} t_ifc_dsc;


/*
** Host controller descriptor
*/
typedef struct _t_port_dsc  t_port_dsc;
typedef struct
{
  t_usbh_hc       * hc;                         /* HC descriptor */
  t_usbh_unit_id    unit;                       /* unit ID */

  uint8_t           state;                          /* current state */
  uint8_t           req;                            /* request */
  t_port_dsc      * daddr2port_dsc[USBH_MAX_PORTS]; /* address to hub port conversion table */

  t_usbh_transfer * tr_fuht;                    /* first active transfer */
  t_usbh_transfer * pd_fuht;                    /* pending list first uht */
#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 ) && ( OAL_PREEMPTIVE == 0 )
  uint8_t           cframe;                     /* current frame - for timeout handling without RTOS */
#endif
} t_hc_dsc;


/*
** Connected port descriptor
*/
struct _t_port_dsc
{
  t_hc_dsc        * p_hc_dsc;        /* pointer to host controller decriptor */
#if ( USBH_MAX_EXT_HUBS != 0 )
  t_hub_dsc       * p_hub_dsc;       /* HUB descriptor port is attached */
  t_hub_dsc       * p_loc_hub_dsc;   /* local HUB descriptor (in case the port has a HUB) */
#endif
  uint16_t          state;           /* USBH_STATE_... */
  uint8_t           req;             /* request (USBH_PORT_REQ_...) */
  uint8_t           port;            /* HUB driver specific port identifier number */
  uint8_t           level;           /* port level (HUB depth) */
  uint8_t           rwkup_flags;     /* remote wakeup feature status (supported, enabled/disabled) */
  uint8_t           speed;           /* speed of the port */
  uint8_t           daddr_assigned;  /* assigned device address */
  uint8_t           daddr;           /* current device address */
  t_usbh_test_mode  test_mode;       /* test mode */

  uint32_t          mount_count;     /* mount counter */

  uint16_t          vid;             /* vendor ID */
  uint16_t          pid;             /* product ID */

  t_usbh_ep_hdl     ep0_hdl;      /* EP0 handle */

  t_ifc_dsc         ifc_dsc[USBH_MAX_INTERFACE_PER_DEVICE]; /* interface descriptors */
};


#if ( USBH_MAX_EXT_HUBS != 0 )

/* callback function for _usbh_hub_find_all_ports() */
typedef void ( * t_hub_find_port_fn ) ( t_port_dsc * p_port_dsc );
#endif


static t_usbh_enum_failed_cb    p_enum_failed_cb;   /* enumeration failed callback function */
static t_usbh_config_select_cb  p_config_select_cb; /* configuration select callback function */

#if ( USBH_MAX_EXT_HUBS != 0 )
static t_hub_dsc  hub_dsc[USBH_MAX_EXT_HUBS];         /* HUB descriptors */
#endif

static t_usbh_cd    * cd_dsc[USBH_MAX_CLASS_DRIVERS]; /* installed class drivers */

static t_port_dsc     port_dsc[USBH_MAX_PORTS];       /* HUB port descriptors */

static t_hc_dsc       hc_dsc[USBH_MAX_HOST_CONTROLLERS]; /* host controller descriptor array */

static uint32_t       mount_count;        /* mount count */

static oal_mutex_t    creq_event_mutex;   /* caller request event mutex */
static oal_event_t    creq_event;         /* caller request event */
#ifdef DEBUG_
oal_task_id_t  creq_event_task_id; /* caller request event  task ID */
#else
static oal_task_id_t  creq_event_task_id; /* caller request event  task ID */
#endif

static oal_mutex_t    block_event_mutex;  /* mutex for tasks waiting for block event to be free */
static oal_event_t    block_event;        /* block event */

static oal_mutex_t    usbh_mutex;         /* general mutex */
static oal_mutex_t    control_mutex;      /* mutex for control channel transfers */

/***** port manager task *****/
oal_event_t        usbh_pmgr_event;       /* port manager event group */
oal_task_id_t      usbh_pmgr_task_id;     /* port manager task ID */
static oal_task_t  usbh_pmgr_task_tcb;    /* port manager task */

/* USB host PMGR task descriptor */
OAL_TASK_FN( usbh_pmgr_task_fn );
OAL_TASK_DSC( "USBH_PMGR"
             , usbh_pmgr_task_fn
             , USBH_PMGR_TASK_PRIORITY
             , USBH_PMGR_TASK_STACK_SIZE );


/***** port manager request task *****/
static oal_event_t    usbh_pmgr_req_event;    /* port manager request state change event */
#ifdef DEBUG_
oal_task_id_t  usbh_pmgr_req_task_id;  /* port manager request task ID */
#else
static oal_task_id_t  usbh_pmgr_req_task_id;  /* port manager request task ID */
#endif
static oal_task_t     usbh_pmgr_req_task_tcb; /* port manager request task */

OAL_TASK_FN( usbh_pmgr_req_task_fn );
OAL_TASK_DSC( "USBH_PMGR_REQ"
             , usbh_pmgr_req_task_fn
             , USBH_PMGR_REQ_TASK_PRIORITY
             , USBH_PMGR_REQ_TASK_STACK_SIZE );


/* function prototypes */
static t_usbh_ifc_hdl _usbh_encode_ifc_hdl ( t_port_dsc * p_port_dsc
                                            , t_ifc_dsc * p_ifc_dsc );

static int _usbh_decode_ifc_hdl ( t_usbh_ifc_hdl ifc_hdl
                                 , t_port_dsc * * p_port_dsc
                                 , t_ifc_dsc * * p_ifc_dsc );

static int _usbh_decode_ep_hdl ( t_usbh_ep_hdl eph
                                , t_port_dsc * * p_port_dsc
                                , uint16_t * p_deph );

#if ( USBH_MAX_EXT_HUBS != 0 )
static int _usbh_hub_find_all_ports ( t_hub_dsc * p_hub_dsc
                                     , t_hub_find_port_fn hub_find_port_fn
                                     , uint8_t dir );
#endif

static int _usbh_rwkup ( t_port_dsc * p_port_dsc
                        , uint8_t rwkup_en );

#if ( USBH_MAX_EXT_HUBS != 0 )
static void _usbh_suspend_priv_cb ( t_port_dsc * p_port_dsc );
#endif

static void _usbh_suspend_priv ( t_hc_dsc * p_hc_dsc
                                , t_port_dsc * p_port_dsc
                                , uint8_t rwkup_en );

#if ( USBH_MAX_EXT_HUBS != 0 )
static void _usbh_resume_priv_cb ( t_port_dsc * p_port_dsc );
#endif

static void _usbh_resume_priv ( t_hc_dsc * p_hc_dsc
                               , t_port_dsc * p_port_dsc );

static int _usbh_suspend_resume ( t_usbh_port_hdl port_hdl
                                 , uint8_t req );

static int _usbh_pmgr_check ( uint8_t b_allow );

static int _usbh_pmgr_request ( t_hc_dsc * p_hc_dsc
                               , uint8_t hc_req
                               , t_port_dsc * p_port_dsc
                               , uint8_t port_req );

static void _usbh_port_disconnect ( t_port_dsc * p_port_dsc );

static void _usbh_port_close ( t_port_dsc * p_port_dsc, uint8_t b_clear );

static void _usbh_port_change ( t_hc_dsc * p_hc_dsc
                               , t_hub_dsc * p_hub_dsc
                               , uint8_t port
                               , uint8_t state );

static int _usbh_search_ifc ( t_port_dsc * p_port_dsc
                             , t_usbh_ep_hdl ep0_hdl
                             , t_usbh_ep_hub_inf * ep_hub_inf );

static void _usbh_enumerate ( t_port_dsc * p_port_dsc
                             , uint8_t state );

static void _usbh_pmgr_scan ( void );

static void _usbh_pending_start ( t_hc_dsc * p_hc_dsc );

static void _usbh_pending_add ( t_hc_dsc * p_hc_dsc
                               , t_usbh_transfer * uht );

static void _usbh_pending_remove ( t_port_dsc * p_port_dsc );

static void _usbh_transfer_add ( t_hc_dsc * p_hc_dsc
                                , t_usbh_transfer * uht );

static void _usbh_transfer_remove ( t_hc_dsc * p_hc_dsc
                                   , t_usbh_transfer * uht );

static void _usbh_transfer_close ( t_hc_dsc * p_hc_dsc
                                  , t_usbh_transfer * uht
                                  , uint8_t b_lock );

static int _usbh_transfer_start ( t_hc_dsc * p_hc_dsc
                                 , t_port_dsc * p_port_dsc
                                 , t_usbh_transfer * uht );



/******************************************************************************/
/******************** Handle encode/decode functions **************************/
/******************************************************************************/


/*
** Encode interface handle.
** INPUT: p_port_dsc - pointer to port descriptor
**        p_ifc_dsc - pointer to interface descriptor
** RETURN: interface handle
*/
static t_usbh_ifc_hdl _usbh_encode_ifc_hdl ( t_port_dsc * p_port_dsc
                                            , t_ifc_dsc * p_ifc_dsc )
{
  return USBH_IFCH_VAL( p_port_dsc - port_dsc
                       , p_ifc_dsc - p_port_dsc->ifc_dsc
                       , p_port_dsc->mount_count );
}


/*
** Decode interface handle and check whether the handle is still valid
** INPUT: ifc_hdl - interface handle
** OUTPUT: p_port_dsc - pointer to port descriptor
**         p_ifc_dsc - pointer to interface descriptor
** RETURN: USBH_SUCCESS - valid handle / USBH_ERR_INVALID - invalid handle
*/
static int _usbh_decode_ifc_hdl ( t_usbh_ifc_hdl ifc_hdl
                                 , t_port_dsc * * p_port_dsc
                                 , t_ifc_dsc * * p_ifc_dsc )
{
  int  rc;

  rc = USBH_ERR_INVALID;
  if ( ifc_hdl != USBH_IFC_HDL_INVALID )
  {
    *p_port_dsc = port_dsc + IFCH_PORT_IDX_GET( ifc_hdl );
    if ( ( *p_port_dsc >= port_dsc ) && ( *p_port_dsc < ( port_dsc + USBH_MAX_PORTS ) ) )
    {
      if ( IFCH_MOUNT_COUNT_GET( ifc_hdl ) == ( ( *p_port_dsc )->mount_count ) )
      {
        *p_ifc_dsc = ( ( *p_port_dsc )->ifc_dsc ) + IFCH_IFC_IDX_GET( ifc_hdl );
        rc = USBH_SUCCESS;
      }
    }
  }

  return rc;
} /* _usbh_decode_ifc_hdl */


/*
** Decode endpoint handle. Check if mount count is valid, gets
** pointer to port descriptor and low level driver endpoint handle
**
** Input: eph - endpoint handle
** Output: p_port_dsc - where to write the pointer to the port descriptor
**         p_deph - LL endpoint handle
** Return: USBH_SUCCESS / USBH_ERR_INVALID
*/
static int _usbh_decode_ep_hdl ( t_usbh_ep_hdl eph
                                , t_port_dsc * * p_port_dsc
                                , uint16_t * p_deph )
{
  int          rc;
  t_port_dsc * p_loc_port_dsc;
  uint16_t     deph;

  rc = USBH_ERR_INVALID;
  if ( eph != USBH_EP_HDL_INVALID )
  {
    deph = EPH_DRV_DEPH_GET( eph );
    p_loc_port_dsc = port_dsc + EPH_PORT_IDX_GET( eph );
    if ( p_loc_port_dsc->mount_count == EPH_MOUNT_COUNT_GET( eph ) )
    {
      *p_port_dsc = p_loc_port_dsc;

      /* check if p_hc_dsc is still valid - might happen that the device */
      /* is unplugged in the meantime and as part of disconnect process */
      /* p_hc_dsc became NULL */
      if ( ( p_loc_port_dsc->p_hc_dsc ) != NULL )
      {
        *p_deph = deph;
        rc = USBH_SUCCESS;
      }
    }
  }

  return rc;
} /* _usbh_decode_ep_hdl */


/******************************************************************************/
/****************************** HUB scanning **********************************/
/******************************************************************************/


/*
** Find all direct and indirect (through another HUB) ports
** attached to a HUB.
** INPUT: p_hub_dsc - pointer to HUB descriptor
**        hub_find_port_fn - function to call when a port is found
**        dir - TRUE if need to step upwards in the tree
** RETURN: USBH_SUCCESS or USBH_ERROR
*/
#if ( USBH_MAX_EXT_HUBS != 0 )
static int _usbh_hub_find_all_ports ( t_hub_dsc * p_hub_dsc
                                     , t_hub_find_port_fn hub_find_port_fn
                                     , uint8_t dir )
{
  int          rc;
  t_port_dsc * p_port_dsc;      /* pointer to port descriptor */
  t_port_dsc * p_hub_port_dsc;  /* requested HUB port descriptor */
  t_ifc_dsc  * p_hub_ifc_dsc;   /* requested HUB interface descriptor */
  t_hub_dsc  * p_ahub_dsc;      /* actual HUB descriptor */
  t_port_dsc * p_ahub_port_dsc; /* actual HUB port descriptor */
  t_ifc_dsc  * p_ahub_ifc_dsc;  /* actual HUB interface descriptor */
  uint16_t     port;            /* port number */
  uint8_t      level;           /* level */
  uint8_t      level_end;       /* end level */

  /* intialize variables */
  p_port_dsc = NULL;
  p_hub_port_dsc = NULL;
  p_hub_ifc_dsc = NULL;
  p_ahub_dsc = NULL;
  p_ahub_port_dsc = NULL;
  p_ahub_ifc_dsc = NULL;

  rc = _usbh_decode_ifc_hdl( p_hub_dsc->ifc_hdl, &p_hub_port_dsc, &p_hub_ifc_dsc );
  if ( rc == USBH_SUCCESS )
  {
    /* search for the maximum connection depth on the host controller the HUB */
    /* is attached to. */
    level = 0u;
    for ( port = 0u ; port < USBH_MAX_PORTS ; port++ )
    {
      p_port_dsc = port_dsc + port;
      if ( ( p_port_dsc->p_hc_dsc ) == ( p_hub_port_dsc->p_hc_dsc ) )
      {
        if ( level < ( p_port_dsc->level ) )
        {
          level =  p_port_dsc->level;
        }
      }
    }

    if ( dir == USBH_STEP_UP )             /* need to step up in the tree */
    {
      level_end = p_hub_port_dsc->level;   /* end level is the level of the HUB */
    }
    else                                   /* need to go down in the tree */
    {
      level_end = (uint8_t)( level + 1u );             /* end level is the maximum level plus one */
      level = (uint8_t)( p_hub_port_dsc->level + 1u ); /* intial level is the HUB level plus one */
    }

    while ( ( level != level_end )         /* while current level is not the end level */
           && ( rc == USBH_SUCCESS ) )     /* and no error occuered */
    {
      for ( port = 0u
           ; ( port < USBH_MAX_PORTS ) && ( rc == USBH_SUCCESS )
           ; port++ )                      /* step through all ports */
      {
        p_port_dsc = port_dsc + port;

        /* port is connected to the same host controller as the removed HUB */
        /* and its connection level is the one that is handled */
        if ( ( ( p_port_dsc->p_hc_dsc ) == ( p_hub_port_dsc->p_hc_dsc ) )
            && ( ( p_port_dsc->level ) == level ) )
        {
          /* step through the HUB-s the device is connected to. */
          p_ahub_dsc = p_port_dsc->p_hub_dsc;
          while ( ( p_ahub_dsc != NULL )
                 && ( p_ahub_dsc != p_hub_dsc )
                 && ( rc == USBH_SUCCESS ) )
          {
            rc = _usbh_decode_ifc_hdl( p_ahub_dsc->ifc_hdl, &p_ahub_port_dsc, &p_ahub_ifc_dsc );
            p_ahub_dsc = p_ahub_port_dsc->p_hub_dsc;
          }

          /* the device is indirectly connected to the HUB that is removed */
          if ( ( rc == USBH_SUCCESS )
              && ( p_ahub_dsc == p_hub_dsc ) )
          {
            hub_find_port_fn( p_port_dsc );
          }
        }
      }

      if ( dir == USBH_STEP_UP )  /* step up in the tree */
      {
        --level;                  /* decrease level */
      }
      else                        /* step down */
      {
        ++level;                  /* increase level */
      }
    }
  }

  return rc;
} /* _usbh_hub_find_all_ports */
#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */


/******************************************************************************/
/*********************** Suspend/resume functions *****************************/
/******************************************************************************/


/*
** Enable/disable Remote Wakeup on the device connected to the specific port.
** INPUT: p_port_dsc - port descriptor
**        rwkup_en   - enable device to remotely wakeup the port
** RETURN: USBH_...
*/
static int _usbh_rwkup ( t_port_dsc * p_port_dsc
                        , uint8_t rwkup_en )
{
  int       rc;
  uint16_t  ostate;

  rc = USBH_SUCCESS;

  ostate = (uint16_t)( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED );

  oal_mutex_put( &usbh_mutex );

  if ( rwkup_en != 0 ) /* Remote Wakeup option requested */
  {
    if ( ( ( p_port_dsc->rwkup_flags ) & USBH_REMOTE_WKUP_SUPP ) == 0 )
    {
      rc = USBH_ERR_NOT_AVAILABLE; /* Device does not support remote wakeup */
    }
    else if ( ( ( p_port_dsc->rwkup_flags ) & USBH_REMOTE_WKUP_ACTIVE ) == 0 ) /* Remote Wakeup is disabled on the device */
    {
      rc = usbh_rwkup_enable( p_port_dsc->ep0_hdl );  /* Enable Remote Wakeup on the device */
      if ( rc == USBH_SUCCESS )
      {
        p_port_dsc->rwkup_flags |= USBH_REMOTE_WKUP_ACTIVE;
      }
    }
  }
  else
  {
    if ( ( ( p_port_dsc->rwkup_flags ) & USBH_REMOTE_WKUP_ACTIVE ) != 0 ) /* Remote Wakeup is enabled on the device */
    {
      rc = usbh_rwkup_disable( p_port_dsc->ep0_hdl );  /* Disable Remote Wakeup on the device */
      if ( rc == USBH_SUCCESS )
      {
        p_port_dsc->rwkup_flags &= ~USBH_REMOTE_WKUP_ACTIVE;
      }
    }
  }

  oal_mutex_get( &usbh_mutex );

  /* make sure the status of the port didn't change during setting remote wakeup */
  if ( ( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED ) != ostate )
  {
    rc = USBH_ERR_INVALID;
  }

  return rc;
} /* _usbh_rwkup */


/*
** Suspend device private function callback, which will set all
** non-suspended ports to indirect suspend state.
** INPUT: p_port_dsc - pointer to the port descriptor
*/
#if ( USBH_MAX_EXT_HUBS != 0 )
static void _usbh_suspend_priv_cb ( t_port_dsc * p_port_dsc )
{
  if ( ( ( p_port_dsc->state )
        & ( USBH_STATE_CONNECTED | USBH_STATE_SUSPENDED ) ) == USBH_STATE_CONNECTED )
  {
    p_port_dsc->state |= ( USBH_STATE_SUSPENDED | USBH_STATE_ISUSPENDED );
  }
}
#endif


/*
** Suspend device private function.
** INPUT: p_hc_dsc   - pointer to the host controller descriptor
**        p_port_dsc - pointer to the port descriptor
**        rwkup_en - enable device to remotely wakeup the port
** RETURN: USBH_...
*/
static void _usbh_suspend_priv ( t_hc_dsc * p_hc_dsc
                                , t_port_dsc * p_port_dsc
                                , uint8_t rwkup_en )
{
  int       rc;
  uint16_t  ostate;

#if ( USBH_MAX_EXT_HUBS != 0 )
  t_port_dsc * p_hub_port_dsc;
  t_ifc_dsc  * p_hub_ifc_dsc;
#endif

  rc = USBH_ERROR;

  /* check if the device to be suspended is in connected state and not yet suspended */
  if ( ( ( p_port_dsc->state )
        & ( USBH_STATE_CONNECTED | USBH_STATE_SUSPENDED ) ) == USBH_STATE_CONNECTED )
  {
    rc = USBH_SUCCESS;
  }

  if ( rc == USBH_SUCCESS )
  {
#if ( USBH_MAX_EXT_HUBS != 0 )

    /* device to be suspended is connected to an external HUB */
    if ( ( p_port_dsc->p_hub_dsc ) != NULL )
    {
      /* check if suspend and resume functions are available on the external HUB */
      if ( ( ( p_port_dsc->p_hub_dsc->hub->suspend ) == NULL )
          || ( ( p_port_dsc->p_hub_dsc->hub->resume ) == NULL ) )
      {
        rc = USBH_ERROR;
      }
      else
      {
        p_hub_port_dsc = NULL;
        p_hub_ifc_dsc = NULL;
        rc = _usbh_decode_ifc_hdl( p_port_dsc->p_hub_dsc->ifc_hdl, &p_hub_port_dsc, &p_hub_ifc_dsc );
      }
    }
    else
#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */
    {
      /* check if suspend and resume functions are available on the root HUB */
      if ( ( ( p_hc_dsc->hc->hub->suspend ) == NULL )
          && ( ( p_hc_dsc->hc->hub->resume ) == NULL ) )
      {
        rc = USBH_ERROR;
      }
    }
  }

  /* set remote wakeup if requested */
  if ( rc == USBH_SUCCESS )
  {
    rc = _usbh_rwkup( p_port_dsc, rwkup_en );
  }

#if ( USBH_MAX_EXT_HUBS != 0 )

  /* device to be suspended is a HUB, in this case suspend all downstream devices and set */
  /* ISUSPEND state for devices that were not suspended earlier to avoid further transfer */
  /* execution be able to place those to the pending queue. */
  if ( ( rc == USBH_SUCCESS )
      && ( ( p_port_dsc->p_loc_hub_dsc ) != NULL ) )
  {
    rc = _usbh_hub_find_all_ports( p_port_dsc->p_loc_hub_dsc, _usbh_suspend_priv_cb, USBH_STEP_DOWN );
  }

#endif

  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc->state |= USBH_STATE_SUSPENDED;
    ostate = (uint16_t)( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED );

    oal_mutex_put( &usbh_mutex );

#if ( USBH_MAX_EXT_HUBS != 0 )

    /* device to be suspended is connected to an external HUB */
    if ( ( p_port_dsc->p_hub_dsc ) != NULL )
    {
      /* release global mutex as external HUB suspend function will execute transfers. */
      rc = ( p_port_dsc->p_hub_dsc->hub->suspend )( p_hub_ifc_dsc->dev_hdl, p_port_dsc->port  );
    }
    else
#endif
    {
      rc = ( p_hc_dsc->hc->hub->suspend )( p_hc_dsc->unit, p_port_dsc->port );
    }

    oal_task_sleep( USBH_SUSPEND_RESUME_WAIT );

    oal_mutex_get( &usbh_mutex );

    /* make sure the status of the port didn't change during setting remote wakeup */
    if ( ( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED ) == ostate )
    {
      oal_task_sleep( USBH_SUSPEND_RESUME_WAIT );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }

    if ( ( rc != USBH_SUCCESS )
        && ( rc != USBH_ERR_INVALID ) )
    {
      p_port_dsc->state &= ~USBH_STATE_SUSPENDED;
    }
  }
} /* _usbh_suspend_priv */


/*
** Resume device private function callback, remove suspend flags if
** a port was suspended and if the port was not indirectly suspended
** then it'll intiate resume signaling.
** This function will only get ports connected to an external HUB.
** INPUT: p_port_dsc - pointer to the port descriptor
*/
#if ( USBH_MAX_EXT_HUBS != 0 )
static void _usbh_resume_priv_cb ( t_port_dsc * p_port_dsc )
{
  int          rc;
  t_hub_dsc  * p_hub_dsc;
  t_port_dsc * p_hub_port_dsc;
  t_ifc_dsc  * p_hub_ifc_dsc;
  uint16_t     ostate;

  rc = USBH_SUCCESS;
  if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )    /* port is suspended */
  {
    if ( ( ( p_port_dsc->state ) & USBH_STATE_ISUSPENDED ) == 0u ) /* not indirect suspend */
    {
      p_hub_dsc = p_port_dsc->p_hub_dsc;
      ostate = (uint16_t)( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED );

      /* release global mutex as external HUB resume function will execute transfers */
      /* and also to avoid locked mutex for the resume recovery period. */
      oal_mutex_put( &usbh_mutex );

      p_hub_port_dsc = NULL;
      p_hub_ifc_dsc = NULL;
      rc = _usbh_decode_ifc_hdl( p_hub_dsc->ifc_hdl, &p_hub_port_dsc, &p_hub_ifc_dsc );
      if ( rc == USBH_SUCCESS )
      {
        /* resume device */
        rc = ( p_hub_dsc->hub->resume )( p_hub_ifc_dsc->dev_hdl, p_port_dsc->port  );
      }

      /* wait for resume recovery */
      if ( rc == USBH_SUCCESS )
      {
        oal_task_sleep( USBH_SUSPEND_RESUME_WAIT );
      }

      oal_mutex_get( &usbh_mutex );

      /* make sure port state didn't change during resume signaling */
      if ( ( rc == USBH_SUCCESS )
          && ( ( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED ) != ostate ) )
      {
        rc = USBH_ERR_INVALID;
      }
    }

    if ( rc == USBH_SUCCESS )
    {
      p_port_dsc->state &= ~( USBH_STATE_SUSPENDED | USBH_STATE_ISUSPENDED );
    }
  }
} /* _usbh_resume_priv_cb */
#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */


/*
** Resume device private function.
** This function will resume all upstream devices if necessary.
** E.g.: DEV(1:suspended)->HUB(2:suspended)->HUB(1), if DEV(1) needs
** needs to be resumed then it'll also resume HUB(2).
** INPUT: p_hc_dsc   - pointer to the host controller descriptor
*         p_port_dsc - pointer to the port descriptor
*/
static void _usbh_resume_priv ( t_hc_dsc * p_hc_dsc
                               , t_port_dsc * p_port_dsc )
{
  int       rc;
  uint16_t  ostate;

#if ( USBH_MAX_EXT_HUBS != 0 )
  t_hub_dsc  * p_shub_dsc;       /* suspended HUB descriptor */
  t_port_dsc * p_susp_port_dsc;  /* suspended port descriptor */
  t_hub_dsc  * p_ahub_dsc;       /* actual HUB descriptor */
  t_port_dsc * p_ahub_port_dsc;  /* actual HUB port descriptor */
  t_ifc_dsc  * p_ahub_ifc_dsc;   /* actual HUB interface descriptor */
#endif

  rc = USBH_ERROR;

  /* check if the port is in suspended state */
  if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )
  {
    rc = USBH_SUCCESS;
  }

#if ( USBH_MAX_EXT_HUBS != 0 )
  p_shub_dsc = NULL;
  p_ahub_port_dsc = NULL;
  p_ahub_ifc_dsc = NULL;
  p_susp_port_dsc = NULL;

  /* search for the last suspended upstream HUB (closest to the HC). During the search */
  /* it's not necessary to check for indirect suspend as the top suspended HUB should */
  /* have been suspended directly. */
  p_ahub_dsc = p_port_dsc->p_hub_dsc;
  while ( ( rc == USBH_SUCCESS )      /* and there is no error */
         && ( p_ahub_dsc != NULL ) )  /* iterate while there is next HUB */
  {
    /* get HUB properties */
    rc = _usbh_decode_ifc_hdl( p_ahub_dsc->ifc_hdl, &p_ahub_port_dsc, &p_ahub_ifc_dsc );
    if ( rc == USBH_SUCCESS )
    {
      /* HUB is suspended */
      if ( ( ( p_ahub_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )
      {
        p_shub_dsc = p_ahub_dsc;            /* save suspended HUB info */
        p_susp_port_dsc = p_ahub_port_dsc;
      }

      p_ahub_dsc = p_ahub_port_dsc->p_hub_dsc;  /* get next HUB */
    }
  }

  if ( ( rc == USBH_SUCCESS )
      && ( p_susp_port_dsc == NULL ) )
  {
    p_susp_port_dsc = p_port_dsc;
  }

#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */

  if ( rc == USBH_SUCCESS )
  {
    ostate = (uint16_t)( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED );

#if ( USBH_MAX_EXT_HUBS != 0 )

    oal_mutex_put( &usbh_mutex );

    p_ahub_dsc = p_susp_port_dsc->p_hub_dsc;
    if ( p_ahub_dsc != NULL )  /* the suspended HUB is connected to a HUB */
    {
      rc = _usbh_decode_ifc_hdl( p_ahub_dsc->ifc_hdl, &p_ahub_port_dsc, &p_ahub_ifc_dsc );
      if ( rc == USBH_SUCCESS )
      {
        /* release global mutex as external HUB resume function will execute transfers. */
        rc = ( p_ahub_dsc->hub->resume )( p_ahub_ifc_dsc->dev_hdl, p_susp_port_dsc->port  );
      }
    }
    else
    {
      rc = ( p_hc_dsc->hc->hub->resume )( p_hc_dsc->unit, p_susp_port_dsc->port );
    }

    if ( rc == USBH_SUCCESS )
    {
      oal_task_sleep( USBH_SUSPEND_RESUME_WAIT );
    }

    oal_mutex_get( &usbh_mutex );

    /* if suspended port was resumed correctly then remove suspended flag and */
    /* resume all downstream devices in case a HUB was resumed. */
    if ( ( rc == USBH_SUCCESS )
        && ( ( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED ) == ostate ) )
    {
      p_susp_port_dsc->state &= ~USBH_STATE_SUSPENDED;

      if ( p_shub_dsc == NULL )
      {
        if ( ( p_susp_port_dsc->p_loc_hub_dsc ) != NULL )
        {
          rc = _usbh_hub_find_all_ports( p_susp_port_dsc->p_loc_hub_dsc
                                        , _usbh_resume_priv_cb
                                        , USBH_STEP_DOWN );
        }
      }
      else
      {
        rc = _usbh_hub_find_all_ports( p_shub_dsc
                                      , _usbh_resume_priv_cb
                                      , USBH_STEP_DOWN );
      }
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }

#else /* if ( USBH_MAX_EXT_HUBS != 0 ) */
    oal_mutex_put( &usbh_mutex );

    rc = ( p_hc_dsc->hc->hub->resume )( p_hc_dsc->unit, p_port_dsc->port );
    if ( rc == USBH_SUCCESS )
    {
      oal_task_sleep( USBH_SUSPEND_RESUME_WAIT );
    }

    oal_mutex_get( &usbh_mutex );

    if ( ( rc == USBH_SUCCESS )
        && ( ( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED ) == ostate ) )
    {
      p_port_dsc->state &= ~USBH_STATE_SUSPENDED;
    }
    else
    {
      rc = USBH_ERROR;
    }

#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */
  }

  if ( rc == USBH_SUCCESS )
  {
    _usbh_pending_start( p_hc_dsc );
  }
} /* _usbh_resume_priv */


/*
** Initiate suspend/resume for a port
** INPUT: port_hdl - port handle
**        req - request (USBH_PORT_REQ_SUSPEND, USBH_PORT_REQ_SUSPEND_RWKUP
**                       or USBH_PORT_REQ_RESUME)
** RETURN: USBH_...
*/
static int _usbh_suspend_resume ( t_usbh_port_hdl port_hdl, uint8_t req )
{
  int          rc;
  t_port_dsc * p_port_dsc;
  uint16_t     target_state;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc = (t_port_dsc *)port_hdl;

    rc = _usbh_pmgr_request( NULL, 0, p_port_dsc, req );
    if ( rc == USBH_SUCCESS )
    {
      oal_mutex_get( &usbh_mutex );

      target_state = USBH_STATE_CONNECTED;
      if ( req != USBH_PORT_REQ_RESUME )
      {
        target_state |= USBH_STATE_SUSPENDED;
      }

      if ( ( ( p_port_dsc->state ) & ( USBH_STATE_CONNECTED | USBH_STATE_SUSPENDED ) )
          != target_state )
      {
        rc = USBH_ERROR;
      }

      oal_mutex_put( &usbh_mutex );
    }
  }

  return rc;
} /* _usbh_suspend_resume */


/*
** Suspend a device
** INPUT: port_hdl - port handle
**        rwkup_en - enable device to remotely wakeup the port
** RETURN: USBH_...
*/
int usbh_suspend ( t_usbh_port_hdl port_hdl, uint8_t rwkup_en )
{
  int  rc;

  if ( rwkup_en == 0u )
  {
    rc = _usbh_suspend_resume( port_hdl, USBH_PORT_REQ_SUSPEND );
  }
  else
  {
    rc = _usbh_suspend_resume( port_hdl, USBH_PORT_REQ_SUSPEND_RWKUP );
  }

  return rc;
}


/*
** Resume a device
** INPUT: port_hdl - port handle
** RETURN: USBH_...
*/
int usbh_resume ( t_usbh_port_hdl port_hdl )
{
  int  rc;

  rc = _usbh_suspend_resume( port_hdl, USBH_PORT_REQ_RESUME );

  return rc;
}


/******************************************************************************/
/************************ Port handling functions *****************************/
/******************************************************************************/


/*
** _usbh_pmgr_check
**
** Check if it is allowed to call the function from pmgr_task context.
**
** Input: b_allow - TRUE if pmgr_task context is accepted
** Return: USBH_...
*/
static int _usbh_pmgr_check ( uint8_t b_allow )
{
  int  rc;

  (void)b_allow;

  rc = USBH_SUCCESS;

#if ( OAL_TASK_POLL_MODE == 0 )
  if ( oal_task_get_id() == usbh_pmgr_task_id )
  {
    if ( b_allow == FALSE )
    {
      rc = USBH_ERR_NOT_ALLOWED;
    }
  }

#endif

  return rc;
} /* _usbh_pmgr_check */


/*
** _usbh_pmgr_request
**
** Send a request to the port manager task.
**
** Input: p_hc_dsc  : pointer to HC if request is for the HC
**        hc_req    : HC request
**        p_port_dc : pointer to a port if request is for it
**        port_req  : port request
** Return: USBH_...
*/
static int _usbh_pmgr_request ( t_hc_dsc * p_hc_dsc
                               , uint8_t hc_req
                               , t_port_dsc * p_port_dsc
                               , uint8_t port_req )
{
  int                rc;
  oal_event_flags_t  event_flags;

  rc = USBH_ERR_INVALID;

  oal_mutex_get( &creq_event_mutex );

  oal_mutex_get( &usbh_mutex );

  if ( p_hc_dsc != NULL )
  {
    if ( ( p_hc_dsc >= &( hc_dsc[0] ) )
        && ( p_hc_dsc < &( hc_dsc[USBH_MAX_HOST_CONTROLLERS] ) ) )
    {
      if ( ( ( p_hc_dsc->hc ) != NULL )
          && ( ( ( p_hc_dsc->state ) & USBH_HC_STATE_STARTED ) != 0u ) )
      {
        p_hc_dsc->req = hc_req;
        rc = USBH_SUCCESS;
      }
    }
  }
  else if ( p_port_dsc != NULL )
  {
    if ( ( p_port_dsc >= &( port_dsc[0] ) )
        && ( p_port_dsc < &( port_dsc[USBH_MAX_PORTS] ) ) )
    {
      if ( ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED ) != 0u )
      {
        p_port_dsc->req = port_req;
        rc = USBH_SUCCESS;
      }
    }
  }

  oal_mutex_put( &usbh_mutex );

  if ( rc == USBH_SUCCESS )
  {
    creq_event_task_id = oal_task_get_id();

    oal_event_set( &usbh_pmgr_req_event
                  , USBH_PMGR_REQ_EVENT_FLAG
                  , usbh_pmgr_req_task_id );

#if ( OAL_TASK_POLL_MODE == 0 )
    if ( oal_event_get( &creq_event
                       , OAL_EVENT_FLAG
                       , &event_flags
                       , OAL_WAIT_FOREVER ) != USBH_SUCCESS )
    {
      rc = USBH_ERROR;
    }

#else
    while ( oal_event_get( &creq_event
                          , OAL_EVENT_FLAG
                          , &event_flags
                          , OAL_WAIT_FOREVER ) != USBH_SUCCESS )
    {
      usbh_pmgr_req_task_fn();
    }

#endif /* if ( OAL_TASK_POLL_MODE == 0 ) */
  }

  oal_mutex_put( &creq_event_mutex );

  return rc;
} /* _usbh_pmgr_request */


/*
** _usbh_port_disconnect
**
** Disconnect a port. It'll delete the belonging address from the
** HC and invalidate the port.
**
** Input: p_port_dsc - port descriptor
*/
static void _usbh_port_disconnect ( t_port_dsc * p_port_dsc )
{
  uint8_t  a_ifc;

  /* Only disconnect port if not in disconnected state. */
  /* It can happen that a disconnection is in progress due to external */
  /* HUB port change or re-enumeration (etc.) and the device is removed */
  /* from the root HUB to which this port is directly/indirectly connected */
  if ( ( ( p_port_dsc->state ) & USBH_STATE_DISCONNECTED ) == 0u )
  {
    p_port_dsc->state = USBH_STATE_DISCONNECTED;
    p_port_dsc->test_mode = USBH_TEST_MODE_OFF;
    p_port_dsc->rwkup_flags = 0u;
    p_port_dsc->speed = 0u;
    p_port_dsc->vid = 0u;
    p_port_dsc->pid = 0u;

    _usbh_pending_remove( p_port_dsc );

    ++mount_count;
    if ( mount_count == ( 1u << MOUNT_COUNT_BITS ) )
    {                   /* reset mount count to one to ensure */
      mount_count = 1u; /* 0 means invalid */
    }

    p_port_dsc->mount_count = mount_count;

    for ( a_ifc = 0 ; a_ifc < USBH_MAX_INTERFACE_PER_DEVICE ; a_ifc++ )
    {
      p_port_dsc->ifc_dsc[a_ifc].state = USBH_STATE_DISCONNECTED;
    }
  }
} /* _usbh_port_disconnect */


/*
** _usbh_port_close
**
** Close a port, disconnect all interfaces and clears the port if needed.
**
** Input: p_port_dsc - pointer to port descriptor
**        b_clear - TRUE if port needs to be cleared
*/
static void _usbh_port_close ( t_port_dsc * p_port_dsc, uint8_t b_clear )
{
  uint8_t     a_ifc;
  t_hc_dsc  * p_hc_dsc;
  t_ifc_dsc * p_ifc_dsc;

  oal_mutex_put( &usbh_mutex );

  p_hc_dsc = p_port_dsc->p_hc_dsc;

  /* delete address from host controller driver */
  (void)( p_hc_dsc->hc->drv->del_daddr )( p_hc_dsc->unit, p_port_dsc->daddr );

  /* remove all interfaces */
  for ( a_ifc = 0 ; a_ifc < USBH_MAX_INTERFACE_PER_DEVICE ; a_ifc++ )
  {
    p_ifc_dsc = &( p_port_dsc->ifc_dsc[a_ifc] );
    if ( ( p_ifc_dsc->cd_dsc ) != NULL )
    {
      if ( p_ifc_dsc->cd_dsc->disconnect != NULL )
      {
        (void)( p_ifc_dsc->cd_dsc->disconnect )( p_ifc_dsc->dev_hdl );
      }

      p_ifc_dsc->dev_hdl = USBH_DEV_HDL_INVALID;
      p_ifc_dsc->cd_dsc = NULL;
    }
  }

  oal_mutex_get( &usbh_mutex );

  if ( b_clear == TRUE )
  {
    p_port_dsc->p_hc_dsc->daddr2port_dsc[( p_port_dsc->daddr_assigned ) - 1u] = NULL;
    p_port_dsc->p_hc_dsc = NULL;
#if ( USBH_MAX_EXT_HUBS != 0 )
    p_port_dsc->p_hub_dsc = NULL;      /* invalidate HUB port descriptor */
    p_port_dsc->p_loc_hub_dsc = NULL;  /* invalidate HUB port descriptor */
#endif
  }
} /* _usbh_port_close */


/*
** _usbh_port_change
**
** Check the change required for the port.
**
** Input: p_hc_dsc - pointer to the HC
**        p_hub_dsc - pointer to the HUB
**        port - port number
**        state - state of the port
*/
static void _usbh_port_change ( t_hc_dsc * p_hc_dsc
                               , t_hub_dsc * p_hub_dsc
                               , uint8_t port
                               , uint8_t state )
{
  t_port_dsc * p_port_dsc;
  uint8_t      a_port;

  (void)p_hub_dsc;

  /* check if port is already connected and empty entry */
  p_port_dsc = NULL;
  for ( a_port = 0 ; a_port < USBH_MAX_PORTS ; a_port++ )
  {
    if ( ( ( port_dsc[a_port].state ) == USBH_STATE_FREE )
        && ( p_port_dsc == NULL ) )
    {
      p_port_dsc = &( port_dsc[a_port] );     /* set first empty entry */
    }

    if ( ( ( port_dsc[a_port].p_hc_dsc ) == p_hc_dsc )
        && ( ( port_dsc[a_port].port ) == ( port ) ) )
    {
#if ( USBH_MAX_EXT_HUBS != 0 )
      if ( ( port_dsc[a_port].p_hub_dsc ) == p_hub_dsc )
#endif
      {
        p_port_dsc = &( port_dsc[a_port] );     /* device was already connected */
        break;
      }
    }
  }

  if ( p_port_dsc != NULL )
  {
    p_port_dsc->req = 0u;  /* clear all pending requests */
    if ( ( state & USBH_STATE_CONNECTED ) != 0u )
    {
      if ( ( p_port_dsc->state ) == USBH_STATE_FREE )
      {
        p_port_dsc->p_hc_dsc  = p_hc_dsc;
#if ( USBH_MAX_EXT_HUBS != 0 )
        p_port_dsc->p_hub_dsc = p_hub_dsc;
#endif
        p_port_dsc->port      = port;

        p_port_dsc->state     = USBH_STATE_ENUM;

        for ( a_port = 0
             ; ( a_port < USBH_MAX_PORTS )
             && ( p_hc_dsc->daddr2port_dsc[a_port] ) != NULL
             ; a_port++ )
        {
        }

        p_port_dsc->daddr_assigned = (uint8_t)( a_port + 1u );  /* assign address */
        p_port_dsc->daddr = 0u;                                 /* set current address */
        p_hc_dsc->daddr2port_dsc[a_port] = p_port_dsc;          /* set link between address and port */
      }
      else
      {
        if ( ( ( p_port_dsc->state ) & ( USBH_STATE_CONNECTED | USBH_STATE_ENUM ) )
            == USBH_STATE_CONNECTED )    /* device was connected and enumeration is not active */
        {
          if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )  /* device was suspended */
          {
            p_port_dsc->state &= ~USBH_STATE_SUSPENDED;                  /* clear suspend state */
            p_port_dsc->state |= USBH_STATE_RWKUP;                       /* and set remote wakeup */
          }
          else  /* device was re-connected without a diasconnection event */
          {
#if ( USBH_MAX_EXT_HUBS != 0 )
            if ( ( p_port_dsc->p_loc_hub_dsc ) != NULL )
            {
              _usbh_hub_find_all_ports( p_port_dsc->p_loc_hub_dsc
                                       , _usbh_port_disconnect
                                       , USBH_STEP_UP );
            }

#endif
            (void)_usbh_port_disconnect( p_port_dsc );
            p_port_dsc->state |= USBH_STATE_ENUM;  /* request enumeration */
          }
        }
        else
        {
          p_port_dsc->state = USBH_STATE_DISCONNECTED | USBH_STATE_ENUM;  /* request enumeration */
        }
      }
    }
    else
    {
      /* overcurrent/disconnection occured on a connected device */
      if ( ( ( state & ( USBH_STATE_DISCONNECTED | USBH_STATE_OVERCURRENT ) ) != 0u )
          && ( ( p_port_dsc->state ) != USBH_STATE_FREE )
          && ( ( ( p_port_dsc->state ) & USBH_STATE_DISCONNECTED ) == 0u ) )
      {
#if ( USBH_MAX_EXT_HUBS != 0 )
        if ( ( p_port_dsc->p_loc_hub_dsc ) != NULL )
        {
          _usbh_hub_find_all_ports( p_port_dsc->p_loc_hub_dsc
                                   , _usbh_port_disconnect
                                   , USBH_STEP_UP );
        }

#endif
        (void)_usbh_port_disconnect( p_port_dsc );
      }
    }
  }
} /* _usbh_port_change */


/*
** _usbh_search_ifc
** Search interface for the current device.
**
** Input: p_port_dsc - port descriptor
**        ep0_hdl - endpoint0 handle
**        ep_hub_inf - endpoint HUB information
** Return: USBH_SUCCESS / error / USBH_ERR_RESET_REQUEST
*/
static int _usbh_search_ifc ( t_port_dsc * p_port_dsc
                             , t_usbh_ep_hdl ep0_hdl
                             , t_usbh_ep_hub_inf * ep_hub_inf )
{
  int                      rc;         /* return code */
  t_hc_dsc               * p_hc_dsc;   /* pointer to host controller descriptor */
  t_usbh_dev_dsc           dev_dsc;    /* device descriptor */
  t_usbh_cfg_dsc           cfg_dsc;    /* configuration descriptor */
  t_usbh_ifc_dsc           ifc_dsc;    /* interface descriptor */
  t_usbh_ifc_hdl           ifc_hdl;    /* interface handle */
  uint8_t                * dsc;        /* current descriptor pointer */
  t_usbh_ep_hdl          * p_ep_hdl;   /* pointer to endpoint handles */
  const t_usbh_cd_ep_dsc * cd_ep_dsc;  /* required class driver endpoint descriptor */
  uint16_t                 ifc_pos;    /* interface position */
  uint16_t                 i;          /* counter */
  uint16_t                 j;          /* counter */
  uint8_t                  cfg;        /* configuration */
  uint8_t                  sc;         /* one if set configuration was executed */
  uint8_t                  cd;         /* go through class drivers */


  p_hc_dsc = p_port_dsc->p_hc_dsc;
  dsc = NULL;
  p_ep_hdl = NULL;
  ifc_pos = 0u;
  cd = 0u;
  sc = 0u;

  /* see what device is this */
  rc = usbh_get_dev_dsc( ep0_hdl, &dev_dsc );
  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc->vid = dev_dsc.vid;              /* save vendor ID */
    p_port_dsc->pid = dev_dsc.pid;              /* save product ID */

    cfg = 0;                                    /* set first configuration to scan */
    if ( p_config_select_cb != NULL )           /* if configuration select callback is available */
    {
      cfg = (p_config_select_cb)( p_port_dsc, dev_dsc.vid, dev_dsc.pid ); /* then call it */
      if ( cfg != USBH_CONFIG_SELECT_ALL )                                /* if specific configuration was selected */
      {
        if ( cfg < dev_dsc.ncfg )               /* and it is in valid range */
        {
          dev_dsc.ncfg = (uint8_t)( cfg + 1 );  /* then set no. configurations to requested + 1 */
        }                                       /* to avoid processing non-requested configurations */
        else
        {
          rc = USBH_ERR_INVALID;                /* invalid configuration requested */
        }
      }
    }


    /* go through all configurations and find for valid class drivers while no interfaces
       were mounted - to avoid mounting interfaces from different configurations */
    for ( cfg = 0
         ; ( cfg < dev_dsc.ncfg )
         && ( ifc_pos == 0 )
         && ( rc == USBH_SUCCESS )
         ; cfg++ )
    {
      rc = usbh_get_cfg_dsc( ep0_hdl, cfg, &cfg_dsc );                    /* get configuration descriptor */
      if ( rc == USBH_SUCCESS )
      {
        dsc = usbh_get_next_cfg_dsc();
        while ( ( ifc_pos < USBH_MAX_INTERFACE_PER_DEVICE )
               && ( rc == USBH_SUCCESS ) )
        {
          /* try to connect actual interface (if any) if no more descriptors available or interface descriptor */
          if ( ( dsc == NULL ) || ( USBDSC_TYPE( dsc ) == STDDTYPE_INTERFACE ) )
          {
            if ( p_port_dsc->ifc_dsc[ifc_pos].dev_hdl != USBH_DEV_HDL_INVALID )     /* previous class driver to be validated */
            {
              if ( sc == 0 )                                            /* no set configuration was executed */
              {
                rc = usbh_set_config( ep0_hdl, cfg_dsc.ndx );           /* set configuration only if it wasn't done yet */
                if ( rc != USBH_SUCCESS )
                {
                  break;
                }

                if ( ( cfg_dsc.attrib & ATTRIB_REMOTE_WKUP_MASK ) != 0 ) /* check if device supports remote wakeup */
                {
                  p_port_dsc->rwkup_flags = USBH_REMOTE_WKUP_SUPP;       /* store if yes */
                }
                else
                {
                  p_port_dsc->rwkup_flags = 0;
                }

                sc = 1;
              }

              ifc_hdl = _usbh_encode_ifc_hdl( p_port_dsc, &p_port_dsc->ifc_dsc[ifc_pos] );
              rc = ( cd_dsc[cd]->connect )( p_port_dsc->ifc_dsc[ifc_pos].dev_hdl, ifc_hdl );
              if ( rc == USBH_SUCCESS )
              {
                p_port_dsc->ifc_dsc[ifc_pos].cd_dsc = cd_dsc[cd];
                ++ifc_pos;
              }
              else
              {
                if ( rc == USBH_ERR_RESET_REQUEST )
                {
                  break;
                }

                p_port_dsc->ifc_dsc[ifc_pos].dev_hdl = USBH_DEV_HDL_INVALID; /* invalidate current device handle */
                rc = USBH_SUCCESS;                                           /* connection failure doesn't mean to drop whole device */
              }
            }

            if ( dsc == NULL )
            {
              break;            /* stop processing - no more descriptors */
            }
          }

          /* Process current descriptor */
          switch ( USBDSC_TYPE( dsc ) )
          {
            /* INTERFACE descriptor found */
            case STDDTYPE_INTERFACE:
              if ( ifc_pos < USBH_MAX_INTERFACE_PER_DEVICE )
              {
                uint8_t  _cd;
                usbh_get_ifc_dsc( dsc, &ifc_dsc );  /* get interface information */

                /* search for a class driver that matches VID and PID of this device to ensure check */
                /* procedure on the right class driver */

                for ( _cd = 0 ; _cd < USBH_MAX_CLASS_DRIVERS ; _cd++ )
                {
                  if ( ( cd_dsc[_cd] != NULL ) && ( cd_dsc[_cd]->vid == dev_dsc.vid ) && ( cd_dsc[_cd]->pid == dev_dsc.pid ) )
                  {
                    cd = _cd;
                    break;
                  }
                }

                for ( _cd = 0 ; _cd < USBH_MAX_CLASS_DRIVERS ; _cd++ )
                {
                  if (
                      ( cd_dsc[cd] != NULL )
                      &&
                      (
                       ( cd_dsc[cd]->vid == 0 )
                       || ( cd_dsc[cd]->vid && ( cd_dsc[cd]->vid == dev_dsc.vid ) && ( cd_dsc[cd]->pid == dev_dsc.pid ) )
                      )
                     )
                  {
                    t_usbh_dsc_par  dsc_par;

                    dsc_par.dev = &dev_dsc;
                    dsc_par.cfg = &cfg_dsc;
                    dsc_par.ifc = &ifc_dsc;
                    p_ep_hdl = ( cd_dsc[cd]->check )( p_port_dsc
                                                     , &dsc_par
                                                     , ep0_hdl
                                                     , &p_port_dsc->ifc_dsc[ifc_pos].dev_hdl );
                    if ( ( p_port_dsc->ifc_dsc[ifc_pos].dev_hdl ) != USBH_DEV_HDL_INVALID )     /* class driver found? */
                    {
                      if ( p_ep_hdl )                                 /* endpoints required */
                      {
                        i = 0u;
                        cd_ep_dsc = cd_dsc[cd]->ep_dsc;
                        while ( *cd_ep_dsc )
                        {
                          for ( j = 0u ; j < USBH_EP_DSC_n( *cd_ep_dsc ) ; j++, i++ )
                          {                                     /* set control endpoint and reset everything else */
                            if ( USBH_EP_DSC_t( *cd_ep_dsc ) == USBH_TYPE_CONTROL )
                            {
                              *( p_ep_hdl + i ) = ep0_hdl;
                            }
                            else
                            {
                              *( p_ep_hdl + i ) = USBH_EP_HDL_INVALID;
                            }
                          }

                          ++cd_ep_dsc;
                        }
                      }

                      break;                                        /* valid class driver found */
                    }
                  }

                  if ( ++cd == USBH_MAX_CLASS_DRIVERS )
                  {
                    cd = 0;
                  }
                }
              }

              break;

            /* ENDPOINT descriptor found */
            case STDDTYPE_ENDPOINT:
              if ( ( p_port_dsc->ifc_dsc[ifc_pos].dev_hdl ) != USBH_DEV_HDL_INVALID )  /* valid class driver for current interface */
              {
                if ( p_ep_hdl )                    /* endpoints required */
                {
                  t_usbh_ep_dsc  ep_dsc;
                  usbh_get_ep_dsc( dsc, &ep_dsc ); /* get endpoint information */

                  i = 0u;
                  cd_ep_dsc = cd_dsc[cd]->ep_dsc;  /* first endpoint type descriptor */
                  while ( *cd_ep_dsc )             /* go through all required endpoints */
                  {
                    for ( j = 0u ; j < USBH_EP_DSC_n( *cd_ep_dsc ) ; j++, i++ )
                    {
                      if ( *( p_ep_hdl + i ) == USBH_EP_HDL_INVALID ) /* current endpoint is still not added */
                      {
                        if ( ( ep_dsc.type & 3 ) == USBH_EP_DSC_t( *cd_ep_dsc ) )
                        {                                             /* current type is required? */
                          if ( ( ( ep_dsc.address > 0x80 ) && ( USBH_EP_DSC_d( *cd_ep_dsc ) == USBH_DIR_IN ) )
                              || ( ( ep_dsc.address < 0x80 ) && ( USBH_EP_DSC_d( *cd_ep_dsc ) == USBH_DIR_OUT ) ) )
                          {                                           /* check if direction matches */
                            t_usbh_ep_inf  ep_inf;
                            uint16_t       d_ep_hdl;

                            /* Add EP to HC */
                            ep_inf.daddr = p_port_dsc->daddr;
                            ep_inf.ep = (uint8_t)( ep_dsc.address & 0x7f );
                            ep_inf.type = (uint8_t)USBH_EP_DSC_t( *cd_ep_dsc );
                            ep_inf.dir = (uint8_t)USBH_EP_DSC_d( *cd_ep_dsc );
                            ep_inf.psize = ep_dsc.psize;
                            ep_inf.interval = ep_dsc.interval;

                            rc = ( p_hc_dsc->hc->drv->add_ep )( p_hc_dsc->unit, &ep_inf, ep_hub_inf, &d_ep_hdl );

                            /* generate endpoint handle if HC succeded to add */
                            if ( rc == USBH_SUCCESS )
                            {
                              *( p_ep_hdl + i ) = USBH_EPH_VAL( d_ep_hdl, p_port_dsc - port_dsc, p_port_dsc->mount_count );
                            }

                            break;                                  /* endpoint found - exit loop */
                          }
                        }
                      }
                    }

                    ++cd_ep_dsc;
                  }
                }
              }

              break;

            /* unknown descriptor */
            default:
              if ( ( p_port_dsc->ifc_dsc[ifc_pos].dev_hdl ) != USBH_DEV_HDL_INVALID )   /* valid class driver for current interface */
              {
                if ( cd_dsc[cd]->descriptor != NULL )           /* unknown descriptor, call class driver descriptor */
                {                                               /* handler if present */
                  rc = ( cd_dsc[cd]->descriptor )( p_port_dsc->ifc_dsc[ifc_pos].dev_hdl, dsc );
                }
              }

              break;
          } /* switch */

          dsc = usbh_get_next_cfg_dsc();
        }
      }
    }

    /* couldn't mount any class drivers */
    if ( ifc_pos == 0u )
    {
      p_port_dsc->ifc_dsc[ifc_pos].dev_hdl = USBH_DEV_HDL_INVALID; /* invalidate current device handle */
      if ( p_enum_failed_cb != NULL )
      {
        (p_enum_failed_cb)( p_port_dsc, dev_dsc.vid, dev_dsc.pid );
      }
    }
  }

  return rc;
} /* _usbh_search_ifc */


/*
** _usbh_enumerate
**
** Enumerate a device on a specified port
*/
static void _usbh_enumerate ( t_port_dsc * p_port_dsc, uint8_t state )
{
  int                rc;
  t_hc_dsc         * p_hc_dsc;
  uint8_t            reset_req_retry; /* reset request retry counter */
  uint8_t            enum_retry;      /* enumeration retry counter */
  uint8_t            tmp;
  t_usbh_ep_hdl      epdef;           /* default EP handle */
  t_usbh_ep_hdl      ep0_hdl;         /* EP0 handle after set address */
  uint16_t           d_ep0_hdl;       /* HC EP0 handle */
  t_usbh_ep_hub_inf  ep_hub_inf;      /* EP HUB information */
  t_usbh_ep_inf      ep_inf;          /* EP information */
  uint16_t           nstate;          /* new state */

#if ( USBH_MAX_EXT_HUBS != 0 )
  t_hub_dsc  * p_hub_dsc;
  t_port_dsc * p_hub_port_dsc;
  t_ifc_dsc  * p_hub_ifc_dsc;
  t_hub_dsc  * p_hubds_dsc;
  t_port_dsc * p_hubds_port_dsc;
  t_ifc_dsc  * p_hubds_ifc_dsc;
  uint8_t      hub_port;
  uint8_t      b_found;
#endif

  p_hc_dsc  = p_port_dsc->p_hc_dsc;

  rc = USBH_SUCCESS;

  epdef = USBH_EP_HDL_INVALID;

  /* set EP0 HUB information */
  ep_hub_inf.hub_port = p_port_dsc->port;
  ep_hub_inf.hub_daddr = 0;
  ep_hub_inf.hub_speed = 0;

#if ( USBH_MAX_EXT_HUBS != 0 )
  hub_port = 0u;
  p_hub_dsc = p_port_dsc->p_hub_dsc;
  if ( p_hub_dsc != NULL )
  {
    b_found = FALSE;
    p_hubds_dsc = NULL;
    rc = _usbh_decode_ifc_hdl( p_hub_dsc->ifc_hdl, &p_hub_port_dsc, &p_hub_ifc_dsc );
    if ( rc == USBH_SUCCESS )
    {
      hub_port = p_hub_port_dsc->port;
      p_hubds_dsc = p_hub_port_dsc->p_hub_dsc;
      while ( ( p_hubds_dsc != NULL )
             && ( rc == USBH_SUCCESS )
             && ( b_found == FALSE ) )
      {
        rc = _usbh_decode_ifc_hdl( p_hubds_dsc->ifc_hdl, &p_hubds_port_dsc, &p_hubds_ifc_dsc );
        if ( rc == USBH_SUCCESS )
        {
          if ( ( p_hubds_port_dsc->speed ) > ( p_hub_port_dsc->speed ) )
          {
            b_found = TRUE;
          }
          else
          {
            hub_port = p_hubds_port_dsc->port;
            p_hubds_dsc = p_hubds_port_dsc->p_hub_dsc;
          }
        }
      }
    }

    if ( rc == USBH_SUCCESS )
    {
      if ( b_found == FALSE )
      {
        ep_hub_inf.hub_daddr = p_hub_port_dsc->daddr;  /* save address and speed to have a valid */
        ep_hub_inf.hub_speed = p_hub_port_dsc->speed;  /* information the device is attached to */
      }
      else
      {
        ep_hub_inf.hub_port = hub_port;                  /* save port number the device/HUB is connected to */
        ep_hub_inf.hub_daddr = p_hubds_port_dsc->daddr;  /* save HUB device address */
        ep_hub_inf.hub_speed = p_hubds_port_dsc->speed;  /* save HUB speed */
      }
    }
  }

#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */

  if ( rc == USBH_SUCCESS )
  {
    /* set EP0 information */
    ep_inf.daddr = p_port_dsc->daddr_assigned;
    ep_inf.ep = 0;
    ep_inf.type = USBH_TYPE_CONTROL;
    ep_inf.dir = USBH_DIR_ANY;
    ep_inf.interval = 0;

    reset_req_retry = 0;
    do      /* reset_req_retry loop */
    {
      enum_retry = 0;
      do    /* enumeration retry loop */
      {
        /* clear all class drivers and set state */
        for ( tmp = 0 ; tmp < USBH_MAX_INTERFACE_PER_DEVICE ; tmp++ )
        {
          p_port_dsc->ifc_dsc[tmp].state = (uint8_t)( state & ~USBH_STATE_ENUM );
          p_port_dsc->ifc_dsc[tmp].cd_dsc = NULL;
        }

        p_port_dsc->state = state; /* save port state */
        p_port_dsc->daddr = 0u;    /* set current address to zero */

        oal_mutex_put( &usbh_mutex );

        /* reset port (and set level for ext. HUB) */
#if ( USBH_MAX_EXT_HUBS != 0 )
        if ( p_hub_dsc != NULL )       /* external HUB */
        {
          p_port_dsc->level = (uint8_t)( p_hub_port_dsc->level + 1u );
          rc = p_hub_dsc->hub->reset( p_hub_ifc_dsc->dev_hdl, p_port_dsc->port, &p_port_dsc->speed );
        }
        else
#endif
        {                              /* root HUB */
          p_port_dsc->level = 0u;
          rc = p_hc_dsc->hc->hub->reset( p_hc_dsc->unit, p_port_dsc->port, &p_port_dsc->speed );
        }

        if ( rc == USBH_SUCCESS )
        {
          /* device speed in set EP0 HUB information */
          ep_hub_inf.dev_speed = p_port_dsc->speed;
          rc = p_hc_dsc->hc->drv->set_ep0_hub_inf( p_hc_dsc->unit, USBH_HC_EP_HDL_DEFAULT, &ep_hub_inf );
        }

        if ( rc == USBH_SUCCESS )
        {
          /* set default EP handle (DEV0/EP0) */
          epdef = USBH_EPH_VAL( USBH_HC_EP_HDL_DEFAULT, p_port_dsc - port_dsc, p_port_dsc->mount_count );
          rc = usbh_get_ep0_max_packet_size( epdef, &ep_inf.psize );     /* get device EP0 max. packet size */
        }

        if ( rc == USBH_SUCCESS )
        {
          rc = usbh_set_address( epdef, p_port_dsc->daddr_assigned );  /* set new address */
        }

        if ( rc == USBH_SUCCESS )
        {
          p_port_dsc->daddr = p_port_dsc->daddr_assigned;

          /* add new endpoint0 to host driver */
          rc = ( p_hc_dsc->hc->drv->add_ep )( p_hc_dsc->unit, &ep_inf, &ep_hub_inf, &d_ep0_hdl );
          if ( rc == USBH_SUCCESS )
          {                                               /* search class driver for this device */
            ep0_hdl = USBH_EPH_VAL( d_ep0_hdl, p_port_dsc - port_dsc, p_port_dsc->mount_count );
            p_port_dsc->ep0_hdl = ep0_hdl;
            rc = _usbh_search_ifc( p_port_dsc, ep0_hdl, &ep_hub_inf );
          }
        }

        oal_mutex_get( &usbh_mutex );

        if ( ( ( p_port_dsc->state ) & ~USBH_STATE_CHANGED ) == ( state & ~USBH_STATE_CHANGED ) )
        {
          if ( rc == USBH_SUCCESS )                     /* successfully enumerated */
          {
            p_port_dsc->state = (uint16_t)( state & ~USBH_STATE_ENUM ); /* clear enumeration flag */
            p_port_dsc->state |= USBH_STATE_OPERATIONAL;
          }
          else
          {
            (void)_usbh_port_disconnect( p_port_dsc );                  /* disconnect port */
            _usbh_port_close( p_port_dsc, FALSE );                      /* close port */
            p_port_dsc->state = (uint16_t)( state & ~USBH_STATE_ENUM ); /* clear enumeration flag */
          }
        }
        else                                          /* port state changed during enumeration */
        {
          nstate = p_port_dsc->state;                 /* save new state */
          (void)_usbh_port_disconnect( p_port_dsc );  /* disconnect port */
          _usbh_port_close( p_port_dsc, FALSE );      /* close port */
          p_port_dsc->state = nstate;                 /* restore new state */
          rc = USBH_ERR_INVALID;                      /* set invalid state to exit loop */
        }

        ++enum_retry;
      }
      while ( ( enum_retry < ENUMERATION_RETRY_COUNT )   /* retry enumeration if retry counter is in range */
             && ( rc != USBH_SUCCESS )                   /* return code is not success, */
             && ( rc != USBH_ERR_RESET_REQUEST )         /* reset request */
             && ( rc != USBH_ERR_REMOVED )               /* removed */
             && ( rc != USBH_ERR_INVALID )               /* or invalid */
             && ( rc != USBH_ERR_NOT_AVAILABLE ) );      /* or resource not available */

      ++reset_req_retry;
    }
    while ( ( reset_req_retry < RESET_REQUEST_RETRY_COUNT )  /* retry enumeration if reset retry counter is in range */
           && ( rc == USBH_ERR_RESET_REQUEST ) );            /* and reset request was requested */
  }
} /* _usbh_enumerate */


/* _usbh_pmgr_scan
**
** Scan and handle changes on all ports
*/
static void _usbh_pmgr_scan ( void )
{
  uint8_t      a_port;
  t_port_dsc * p_port_dsc;
  uint8_t      state;

#if ( USBH_MAX_EXT_HUBS != 0 )
  t_hub_dsc  * p_hub_dsc;
  t_port_dsc * p_hub_port_dsc;
  t_ifc_dsc  * p_hub_ifc_dsc;
#endif

  for ( a_port = 0u ; a_port < USBH_MAX_PORTS ; a_port++ )
  {
    p_port_dsc = &( port_dsc[a_port] );

    if ( ( ( p_port_dsc->state ) & USBH_STATE_DISCONNECTED ) != 0u )
    {
      if ( ( p_port_dsc->state ) == USBH_STATE_DISCONNECTED )
      {
#if ( USBH_MAX_EXT_HUBS != 0 )
        p_hub_dsc = p_port_dsc->p_hub_dsc;
        if ( p_hub_dsc != NULL )
        {
          if ( _usbh_decode_ifc_hdl( p_hub_dsc->ifc_hdl, &p_hub_port_dsc, &p_hub_ifc_dsc ) == USBH_SUCCESS )
          {
            oal_mutex_put( &usbh_mutex );
            p_hub_dsc->hub->disable( p_hub_ifc_dsc->dev_hdl, p_port_dsc->port );   /* disable port */
            oal_mutex_get( &usbh_mutex );
          }
        }
        else
#endif
        {
          /* disable port on root HUB */
          ( p_port_dsc->p_hc_dsc->hc->hub->disable )( p_port_dsc->p_hc_dsc->unit, p_port_dsc->port );
        }

        _usbh_port_close( p_port_dsc, TRUE );
        p_port_dsc->state = USBH_STATE_FREE;
      }
      else
      {
        _usbh_port_close( p_port_dsc, FALSE );
      }
    }
  }

  for ( a_port = 0u ; a_port < USBH_MAX_PORTS ; a_port++ )
  {
    p_port_dsc = &( port_dsc[a_port] );

    if ( ( ( p_port_dsc->state ) & USBH_STATE_ENUM ) != 0u )
    {
      state = USBH_STATE_CONNECTED | USBH_STATE_ENUM;
      if ( ( ( p_port_dsc->state ) & USBH_STATE_DISCONNECTED ) != 0u )
      {
        state |= USBH_STATE_CHANGED;
      }

      _usbh_enumerate( p_port_dsc, state );
    }

    /* check if port was waked up */
    if ( ( ( p_port_dsc->state ) & USBH_STATE_RWKUP ) != 0u )
    {
      p_port_dsc->state &= ~USBH_STATE_RWKUP;
      oal_task_sleep( USBH_SUSPEND_RESUME_WAIT );
      _usbh_pending_start( p_port_dsc->p_hc_dsc );  /* start pending transfers */
    }
  }
} /* _usbh_pmgr_scan */


/*
** Port manager task (port change detect)
** Check for timed out transfers and changes detected on HUB ports.
*/
OAL_TASK_FN( usbh_pmgr_task_fn )
{
  int                  rc;
  oal_event_timeout_t  timeout;
  oal_event_flags_t    event_flags;
  t_hc_dsc           * p_hc_dsc;
  t_hub_scan_inf       hsi[USBH_MAX_PORTS];    /* HUB scan information */
  uint8_t              hsi_pos;
  uint8_t              hsi_cnt;
  uint8_t              a_hc;
  uint8_t              b_req_scan_event;

#if ( USBH_TIMEOUT_CHECK_INTERVAL > 0u )
  t_usbh_transfer * auht;
  t_usbh_transfer * nuht;
  uint8_t           time_diff;
 #if OAL_PREEMPTIVE == 0
  uint32_t          cframe;
 #endif
#endif

#if ( USBH_TIMEOUT_CHECK_INTERVAL > 0u )
  timeout = USBH_TIMEOUT_CHECK_INTERVAL;
#else
  timeout = OAL_WAIT_FOREVER;
#endif

  OAL_TASK_PRE;
#if OAL_PREEMPTIVE
  for ( ; ; )
#endif
  {
    rc = oal_event_get( &usbh_pmgr_event
                       , USBH_PMGR_EVENT_FLAG
                       , &event_flags
                       , timeout );

    oal_mutex_get( &usbh_mutex );

    b_req_scan_event = FALSE;

    /********************************************************/
    /************ CHECK ROOT HUB PORT CHANGES ***************/
    /********************************************************/
    if ( ( rc == OAL_SUCCESS )
        && ( ( event_flags & USBH_PMGR_EVENT_FLAG ) != 0u ) )
    {
      b_req_scan_event = TRUE;

      for ( a_hc = 0
           ; a_hc < USBH_MAX_HOST_CONTROLLERS
           ; a_hc++ ) /* go through all available host controllers */
      {
        p_hc_dsc = &( hc_dsc[a_hc] );
        if ( ( ( p_hc_dsc->state ) == USBH_HC_STATE_STARTED )
            && ( ( p_hc_dsc->req ) != USBH_HC_REQ_STOP ) )
        {
          /* scan for port changes in the root HUB driver */
          rc = p_hc_dsc->hc->hub->scan( p_hc_dsc->unit
                                       , &hsi[0]
                                       , &hsi_cnt );
          if ( rc == USBH_SUCCESS )
          {
            /* step through all new scan information */
            for ( hsi_pos = 0
                 ; hsi_pos < hsi_cnt
                 ; hsi_pos++ )
            {
              _usbh_port_change( p_hc_dsc
                                , NULL
                                , hsi[hsi_pos].port
                                , hsi[hsi_pos].state );
            }
          }
        }
      }
    }

    /********************************************************/
    /******************** CHECK TIMEOUTS ********************/
    /********************************************************/
#if ( USBH_TIMEOUT_CHECK_INTERVAL > 0u )
    for ( a_hc = 0
         ; a_hc < USBH_MAX_HOST_CONTROLLERS
         ; a_hc++ ) /* go through all available host controllers */
    {
      p_hc_dsc = &( hc_dsc[a_hc] );

      if ( ( p_hc_dsc->state ) == USBH_HC_STATE_STARTED )
      {
        auht = p_hc_dsc->tr_fuht;
        if ( auht != NULL )
        {
 #if OAL_PREEMPTIVE != 0
          time_diff = USBH_TIMEOUT_CHECK_INTERVAL;
 #else
          (void)p_hc_dsc->hc->drv->get_frame_number( p_hc_dsc->unit, &cframe );
          time_diff = (uint8_t)( (uint8_t)cframe - ( p_hc_dsc->cframe ) );
          if ( time_diff < USBH_TIMEOUT_CHECK_INTERVAL )
          {
            continue;
          }

          p_hc_dsc->cframe = (uint8_t)cframe;
 #endif

          while ( auht != NULL )  /* go through all transfers */
          {
            nuht = auht->tr_nuht;

            if ( ( ( auht->stimeout ) != USBH_TIMEOUT_DISABLED )     /* timeout process not in disabled */
                && ( ( auht->stimeout ) != USBH_TIMEOUT_STOPPED ) )  /* nor in stopped state */
            {
              if ( ( auht->stimeout ) == USBH_TIMEOUT_RESET_REQ )  /* there a timeout reset request */
              {
                auht->ctimeout = auht->timeout;                /* reset timeout */
                auht->stimeout = USBH_TIMEOUT_STARTED;         /* and set started state */
              }
              else
              {
                /* If timeout occurs then release the mutex, stop the transfer and exit loop in order  */
                /* to stop processing the timeout list (otherwise it can happen that the next transfer */
                /* to be checked for timeout is already completed). */
                if ( ( ( auht->ctimeout ) < USBH_TIMEOUT_CHECK_INTERVAL )
                    || ( ( auht->ctimeout ) < time_diff ) )
                {
                  oal_mutex_put( &usbh_mutex );

                  ( p_hc_dsc->hc->drv->transfer_stop )( auht, USBH_ERR_TIMEOUT );

                  oal_mutex_get( &usbh_mutex );

                  /* restart from the top of the queue as other memebers could have been */
                  /* removed during transfer stop. */
                  nuht = p_hc_dsc->tr_fuht;
                }
                else
                {
                  auht->ctimeout -= time_diff;    /* decrease timeout counter */
                }
              }
            }

            auht = nuht;  /* get next uht in the timeout chain */
          }
        }
      }
    }

#endif /* if ( USBH_TIMEOUT_CHECK_INTERVAL > 0u ) */

    oal_mutex_put( &usbh_mutex );

    /* Send scan request event to pmgr_req task in case an event was received */
    /* from a root or external HUB */
    if ( b_req_scan_event == TRUE )
    {
      oal_event_set( &usbh_pmgr_req_event
                    , USBH_PMGR_REQ_SCAN_EVENT_FLAG
                    , usbh_pmgr_req_task_id );

      event_flags = 0u;
    }
  }
}


/*
** port manager request handler task.
** Handles connection/disconnection on ext. HUB-s, applies changes to
** all ports and executes HC/port requests.
*/
OAL_TASK_FN( usbh_pmgr_req_task_fn )
{
  oal_event_flags_t  event_flags;
  t_port_dsc       * p_port_dsc;
  t_hc_dsc         * p_hc_dsc;
  uint8_t            a_hc;
  uint8_t            a_port;
  uint8_t            b_req_done;

#if ( USBH_MAX_EXT_HUBS != 0 )
  int             rc;
  t_hub_dsc     * p_hub_dsc;
  t_port_dsc    * p_hub_port_dsc;
  t_ifc_dsc     * p_hub_ifc_dsc;
  t_hub_scan_inf  hsi[USBH_MAX_PORTS];       /* HUB scan information */
  uint8_t         hsi_pos;
  uint8_t         hsi_cnt;
  uint8_t         a_hub;
#endif

  OAL_TASK_PRE;
#if OAL_PREEMPTIVE
  for ( ; ; )
#endif
  {
    if ( oal_event_get( &usbh_pmgr_req_event
                       , USBH_PMGR_REQ_EVENT_FLAG | USBH_PMGR_REQ_SCAN_EVENT_FLAG
                       , &event_flags
                       , OAL_WAIT_FOREVER ) == OAL_SUCCESS )
    {
      oal_mutex_get( &usbh_mutex );

      b_req_done = FALSE;

      /* Handle HC stop request and port re-enumerations first. */
      if ( ( event_flags & USBH_PMGR_REQ_EVENT_FLAG ) != 0u )
      {
        /* Check HC stop */
        for ( a_hc = 0u
             ; ( a_hc < USBH_MAX_HOST_CONTROLLERS ) && ( b_req_done == FALSE )
             ; a_hc++ )
        {
          p_hc_dsc = &hc_dsc[a_hc];

          if ( ( ( p_hc_dsc->state ) == USBH_HC_STATE_STARTED )  /* host controller is started */
              && ( ( p_hc_dsc->req ) == USBH_HC_REQ_STOP ) )     /* and requested to stop. */
          {
            /* disconnect all ports attached to the stopped host controller */
            for ( a_port = 0u ; a_port < USBH_MAX_PORTS ; a_port++ )
            {
              p_port_dsc = &( port_dsc[a_port] );

#if ( USBH_MAX_EXT_HUBS != 0 )

              /* If the port is connected to the root HUB then disconnect it */
              if ( ( ( p_port_dsc->p_hc_dsc ) == p_hc_dsc )
                  && ( ( p_port_dsc->p_hub_dsc ) == NULL ) )
              {
                /* If the device is a HUB then disconnect all downstream ports. */
                if ( ( p_port_dsc->p_loc_hub_dsc ) != NULL )
                {
                  _usbh_hub_find_all_ports( p_port_dsc->p_loc_hub_dsc
                                           , _usbh_port_disconnect
                                           , USBH_STEP_UP );
                }

                (void)_usbh_port_disconnect( p_port_dsc );
              }

#else         /* if ( USBH_MAX_EXT_HUBS != 0 ) */
              if ( ( p_port_dsc->p_hc_dsc ) == p_hc_dsc )
              {
                (void)_usbh_port_disconnect( p_port_dsc );
              }

#endif        /* if ( USBH_MAX_EXT_HUBS != 0 ) */
            }

            if ( p_hc_dsc->hc->drv->stop )
            {
              /* stop host controller */
              (void)( p_hc_dsc->hc->drv->stop )( p_hc_dsc->unit );
            }

            p_hc_dsc->state = USBH_HC_STATE_STOPPED;

            p_hc_dsc->req = 0u;

            b_req_done = TRUE;
          }
        }

        /* Check for re-enumeration. */
        for ( a_port = 0u
             ; ( a_port < USBH_MAX_PORTS ) && ( b_req_done == FALSE )
             ; a_port++ )
        {
          p_port_dsc = &port_dsc[a_port];

          if ( ( ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED ) != 0u )
              && ( ( p_port_dsc->req ) == USBH_PORT_REQ_REENUM ) )
          {
            if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )
            {
              _usbh_resume_priv( p_port_dsc->p_hc_dsc, p_port_dsc );
            }

            p_port_dsc->state = USBH_STATE_DISCONNECTED | USBH_STATE_ENUM;
            p_port_dsc->req = 0u;
            b_req_done = TRUE;
          }
        }
      }

      /* Scan event flag was set, in this case scan all external HUBs and apply */
      /* changes to all ports */
      if ( ( event_flags & USBH_PMGR_REQ_SCAN_EVENT_FLAG ) != 0u )
      {
#if ( USBH_MAX_EXT_HUBS != 0 )
        for ( a_hub = 0
             ; a_hub < USBH_MAX_EXT_HUBS
             ; a_hub++ ) /* go through all available HUB drivers */
        {
          p_hub_dsc = &( hub_dsc[a_hub] );
          if ( _usbh_decode_ifc_hdl( p_hub_dsc->ifc_hdl
                                    , &p_hub_port_dsc
                                    , &p_hub_ifc_dsc ) == USBH_SUCCESS )
          {
            oal_mutex_put( &usbh_mutex );

            /* scan for port changes on the external HUB driver */
            rc = p_hub_dsc->hub->scan( p_hub_ifc_dsc->dev_hdl
                                      , &hsi[0]
                                      , &hsi_cnt );

            oal_mutex_get( &usbh_mutex );

            if ( rc == USBH_SUCCESS )
            {
              /* step through all new scan information */
              for ( hsi_pos = 0
                   ; hsi_pos < hsi_cnt
                   ; hsi_pos++ )
              {
                _usbh_port_change( p_hub_port_dsc->p_hc_dsc
                                  , p_hub_dsc
                                  , hsi[hsi_pos].port
                                  , hsi[hsi_pos].state );
              }
            }
          }
        }

#endif  /* if ( USBH_MAX_EXT_HUBS != 0 ) */
      }

      /* Process changes on all ports. */
      _usbh_pmgr_scan();

      /* finally process port related request */
      if ( ( event_flags & USBH_PMGR_REQ_EVENT_FLAG ) != 0u )
      {
        for ( a_port = 0u
             ; ( a_port < USBH_MAX_PORTS ) && ( b_req_done == FALSE )
             ; a_port++ )
        {
          p_port_dsc = &port_dsc[a_port];

          if ( ( ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED ) != 0u )
              && ( ( p_port_dsc->req ) != 0u ) )
          {
            switch ( p_port_dsc->req )
            {
              case USBH_PORT_REQ_SUSPEND:
                _usbh_suspend_priv( p_port_dsc->p_hc_dsc, p_port_dsc, 0 );
                break;

              case USBH_PORT_REQ_SUSPEND_RWKUP:
                _usbh_suspend_priv( p_port_dsc->p_hc_dsc, p_port_dsc, 1 );
                break;

              case USBH_PORT_REQ_RESUME:
                _usbh_resume_priv( p_port_dsc->p_hc_dsc, p_port_dsc );
                break;

              default:
                break;
            } /* switch */

            p_port_dsc->req = 0u;
            b_req_done = TRUE;
          }
        }
      }

      oal_mutex_put( &usbh_mutex );

      if ( ( event_flags & USBH_PMGR_REQ_EVENT_FLAG ) != 0u )
      {
        oal_event_set( &creq_event, OAL_EVENT_FLAG, creq_event_task_id );
      }
    } /* event_get */
  }   /* for - OAL_PREEMPTIVE */
}


/*
** usbh_reenumerate
**
** Request reenumeration of a device
**
** Input: port_hdl - port_handle
** Return: USBH_...
*/
int usbh_reenumerate ( t_usbh_port_hdl port_hdl )
{
  int          rc;
  t_port_dsc * p_port_dsc;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc = (t_port_dsc *)port_hdl;

    rc = _usbh_pmgr_request( NULL, 0, p_port_dsc, USBH_PORT_REQ_REENUM );
    if ( rc == USBH_SUCCESS )
    {
      oal_mutex_get( &usbh_mutex );

      if ( ( ( p_port_dsc->state ) & ( USBH_STATE_CONNECTED | USBH_STATE_SUSPENDED ) )
          != USBH_STATE_CONNECTED )
      {
        rc = USBH_ERROR;
      }

      oal_mutex_put( &usbh_mutex );
    }
  }

  return rc;
} /* usbh_reenumerate */


/*
** usbh_test_mode_device
**
** Enter test mode on a device identified by port handle.
**
** Input: port_hdl - port handle
**        mode     - test mode (USBH_TEST_MODE_...)
** Return: USBH_...
*/
int usbh_test_mode_device ( t_usbh_port_hdl port_hdl, t_usbh_test_mode mode )
{
  int          rc;
  t_port_dsc * p_port_dsc;  /* pointer to port descriptor */
  uint32_t     mount_count; /* mount count */

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc = (t_port_dsc *)port_hdl;

    if ( ( p_port_dsc >= &( port_dsc[0] ) )
        && ( p_port_dsc < &( port_dsc[USBH_MAX_PORTS] ) ) )
    {
      oal_mutex_get( &usbh_mutex );

      if ( ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED ) == 0u )
      {
        rc = USBH_ERROR;            /* device is not connected, return error */
      }
      else if ( ( p_port_dsc->speed ) != USBH_HIGH_SPEED )
      {
        rc = USBH_ERR_NOT_ALLOWED;  /* device is not high speed, return error */
      }
      else
      {
        if ( mode == USBH_TEST_MODE_OFF )                         /* invalid test mode */
        {
          rc = USBH_ERR_NOT_ALLOWED;                              /* return error */
        }
        else                                                      /* need to enable a test */
        {
          if ( ( p_port_dsc->test_mode ) == USBH_TEST_MODE_OFF )  /* port test mode is switched off */
          {
            mount_count = p_port_dsc->mount_count;

            oal_mutex_put( &usbh_mutex );

            /* enable test mode in the device if everything is ok */
            rc = usbh_test_mode_enable( p_port_dsc->ep0_hdl, mode );
            oal_mutex_get( &usbh_mutex );

            if ( ( p_port_dsc->mount_count ) == mount_count )     /* port was not changed */
            {
              if ( rc == USBH_SUCCESS )                           /* test mode is successful */
              {
                p_port_dsc->test_mode = mode;                     /* save test mode */
              }
            }
            else
            {
              rc = USBH_ERROR;
            }
          }
          else                         /* test mode is already active on the device */
          {
            rc = USBH_ERR_NOT_ALLOWED; /* return error */
          }
        }
      }

      oal_mutex_put( &usbh_mutex );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_test_mode_device */


/*
** usbh_test_mode_port
**
** Enter test mode on a HS port identified by host controller ID and port path.
**
** Input: id       - host controller ID
**        p_path   - path to the port
**        path_len - no. entries in the path
**        mode     - test mode (USBH_TEST_MODE_...)
** Return: USBH_...
*/
int usbh_test_mode_port ( uint8_t id, uint8_t * p_path, uint8_t path_len, t_usbh_test_mode mode )
{
  int                      rc;
  t_hc_dsc               * p_hc_dsc;
  t_usbh_root_hub_test_fn  root_hub_test_fn;

#if ( USBH_MAX_EXT_HUBS != 0 )
  t_port_dsc        * p_hub_port_dsc;
  t_ifc_dsc         * p_hub_ifc_dsc;
  t_hub_dsc         * p_hub_dsc;
  t_usbh_hub_test_fn  hub_test_fn;
  uint8_t             path_pos;
  uint8_t             port;
#endif

#if ( USBH_MAX_EXT_HUBS == 0 )
  (void)path_len;
#endif

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    if ( path_len == 0u )
    {
      rc = USBH_ERR_INVALID;
    }
  }

  if ( rc == USBH_SUCCESS )
  {
    p_hc_dsc = &( hc_dsc[id] );

    oal_mutex_get( &usbh_mutex );

#if ( USBH_MAX_EXT_HUBS != 0 )
    p_hub_port_dsc = NULL;
    p_hub_ifc_dsc = NULL;
    if ( path_len > 1u )
    {
      path_pos = 0u;
      port = 0u;
      p_hub_dsc = NULL;
      while ( ( path_pos < ( path_len - 1u ) )  /* go through the path */
             && ( rc == USBH_SUCCESS ) )
      {
        /* search for the current port in the port array */
        for ( port = 0u ; port < USBH_MAX_PORTS ; port++ )
        {
          p_hub_port_dsc = &( port_dsc[port] );
          if ( ( ( p_hub_port_dsc->p_hc_dsc ) == p_hc_dsc )               /* matching host controller */
              && ( ( p_hub_port_dsc->p_hub_dsc ) == p_hub_dsc )           /* and HUB */
              && ( ( p_hub_port_dsc->port ) == *( p_path + path_pos ) ) ) /* and port */
          {
            break;  /* path element found */
          }
        }

        if ( port == USBH_MAX_PORTS )  /* no device attached to the port described by the path */
        {                              /* or path is incorrect */
          rc = USBH_ERR_INVALID;
        }
        else                                                  /* device attached to the port */
        {
          if ( ( p_hub_port_dsc->speed ) != USBH_HIGH_SPEED ) /* port is not HS */
          {                                                   /* in this case return error because */
            rc = USBH_ERR_NOT_ALLOWED;                        /* test mode is only possible for HS devices */
          }
          else                                                /* device is HS */
          {
            p_hub_dsc = p_hub_port_dsc->p_loc_hub_dsc;        /* save pointer of the HUB descriptor */
            ++path_pos;                                       /* and step to the next element */
          }
        }
      }
    }

#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */

    if ( rc == USBH_SUCCESS )
    {
      if ( mode == USBH_TEST_MODE_OFF )             /* invalid test mode */
      {
        rc = USBH_ERR_NOT_ALLOWED;                  /* return error */
      }
      else                                          /* need to enable a test */
      {
#if ( USBH_MAX_EXT_HUBS != 0 )
        if ( p_hub_port_dsc != NULL )               /* need to enter test mode on an ext. HUB port */
        {
          hub_test_fn = p_hub_port_dsc->p_loc_hub_dsc->hub->test;
          if ( hub_test_fn == NULL ) /* there is no test mode in the HUB */
          {
            rc = USBH_ERR_NOT_AVAILABLE;                          /* set error */
          }
          else
          {
            rc = _usbh_decode_ifc_hdl( p_hub_port_dsc->p_loc_hub_dsc->ifc_hdl
                                      , &p_hub_port_dsc
                                      , &p_hub_ifc_dsc );
            if ( rc == USBH_SUCCESS )
            {
              oal_mutex_put( &usbh_mutex );
              hub_test_fn( p_hub_ifc_dsc->dev_hdl, *( p_path + path_len - 1u ), mode );
              oal_mutex_get( &usbh_mutex );
            }
          }
        }
        else
#endif  /* if ( USBH_MAX_EXT_HUBS != 0 ) */
        {                                             /* need to enter test mode on a root HUB port */
          root_hub_test_fn = p_hc_dsc->hc->hub->test;
          if ( root_hub_test_fn == NULL )             /* test mode function is not available */
          {
            rc = USBH_ERR_NOT_AVAILABLE;              /* set error */
          }
          else                                        /* test mode function available, enter test mode */
          {
            oal_mutex_put( &usbh_mutex );
            rc = root_hub_test_fn( p_hc_dsc->unit, *p_path, mode );
            oal_mutex_get( &usbh_mutex );
          }
        }
      }
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_test_mode_port */

/******************************************************************************/
/*************************** General functions ********************************/
/******************************************************************************/


/*
** Get HC memory handle for an interface
** INPUT: ifc_hdl - interface handle
** RETURN: buffer handle
*/
t_hcc_mem_hdl usbh_get_mem_hdl ( t_usbh_ifc_hdl ifc_hdl )
{
  t_port_dsc   * p_port_dsc;
  t_ifc_dsc    * p_ifc_dsc;
  t_hc_dsc     * p_hc_dsc;
  t_hcc_mem_hdl  rc;

  rc = HCC_MEM_INVALID;
  if ( _usbh_pmgr_check( FALSE ) == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    if ( _usbh_decode_ifc_hdl( ifc_hdl, &p_port_dsc, &p_ifc_dsc ) == USBH_SUCCESS )
    {
      p_hc_dsc = p_port_dsc->p_hc_dsc;
      if ( p_hc_dsc->hc->drv->get_mem_hdl )
      {
        rc = ( p_hc_dsc->hc->drv->get_mem_hdl )( p_hc_dsc->unit );
      }

#if HCC_MEM_DEFAULT_BUF_SIZE
      else
      {
        rc = HCC_MEM_DEFAULT;
      }
#endif
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_get_mem_hdl */


/*
** Get device state. Clears changed state
** INPUT: ifc_hdl - interface handle
** RETURN: state - USBH_STATE_...
*/
uint8_t usbh_get_dev_state ( t_usbh_ifc_hdl ifc_hdl )
{
  t_port_dsc * p_port_dsc;
  t_ifc_dsc  * p_ifc_dsc;
  uint8_t      rc;

  rc = USBH_STATE_INVALID;
  if ( _usbh_pmgr_check( FALSE ) == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    if ( _usbh_decode_ifc_hdl( ifc_hdl, &p_port_dsc, &p_ifc_dsc ) == USBH_SUCCESS )
    {
      rc = p_ifc_dsc->state;
      p_ifc_dsc->state &= ~USBH_STATE_CHANGED;

      if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )
      {
        rc |= USBH_STATE_SUSPENDED;
      }
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_get_dev_state */


/*
** usbh_clear_toggle
** Clear data toggle bit for an endpoint
**
** Input: eph - endpoint handle
** Return: USBH_...
*/
int usbh_clear_toggle ( t_usbh_ep_hdl eph )
{
  t_hc_dsc   * p_hc_dsc;
  t_port_dsc * p_port_dsc;
  uint16_t     deph;
  int          rc;

  rc = _usbh_pmgr_check( TRUE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    rc = _usbh_decode_ep_hdl( eph, &p_port_dsc, &deph );
    if ( ( rc == USBH_SUCCESS )
        || ( rc == USBH_ERR_SUSPENDED ) )
    {
      p_hc_dsc = p_port_dsc->p_hc_dsc;

      oal_mutex_put( &usbh_mutex );

      if ( p_hc_dsc != NULL )
      {
        rc = ( p_hc_dsc->hc->drv->clear_toggle )( p_hc_dsc->unit, deph );
      }
    }
    else
    {
      oal_mutex_put( &usbh_mutex );
    }
  }

  return rc;
} /* usbh_clear_toggle */


/*
** usbh_get_ep_inf
** Get endpoint information
**
** Input: eph - endpoint handle
** Output: ep_inf - Endpoint information
**
** Return: USBH_...
*/
int usbh_get_ep_inf ( t_usbh_ep_hdl eph, t_usbh_ep_inf * ep_inf )
{
  t_hc_dsc   * p_hc_dsc;
  t_port_dsc * p_port_dsc;
  uint16_t     deph;
  int          rc;

  rc = _usbh_pmgr_check( TRUE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    rc = _usbh_decode_ep_hdl( eph, &p_port_dsc, &deph );
    if ( ( rc == USBH_SUCCESS )
        || ( rc == USBH_ERR_SUSPENDED ) )
    {
      p_hc_dsc = p_port_dsc->p_hc_dsc;
      rc = ( p_hc_dsc->hc->drv->get_ep_inf )( p_hc_dsc->unit, deph, ep_inf );
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_get_ep_inf */


/*
** usbh_delay
** Delays the required amount of milliseconds using get_frame_number of the first active
** host controller. This will only guaranteed to work if all host controllers has the frame
** counter running even if no device is plugged.
**
** Input: ms - milliseconds to delay
**
*/
void usbh_delay ( uint32_t ms )
{
  t_hc_dsc * p_hc_dsc;
  uint32_t   aframe;
  uint32_t   pframe;
  uint8_t    id;
  int        rc;

  for ( id = 0 ; id < USBH_MAX_HOST_CONTROLLERS ; id++ )
  {
    if ( ( hc_dsc[id].state & USBH_HC_STATE_STARTED ) != 0u )
    {
      p_hc_dsc = hc_dsc + id;
      if ( p_hc_dsc->hc->drv->get_frame_number )
      {
        rc = ( p_hc_dsc->hc->drv->get_frame_number )( p_hc_dsc->unit, &pframe );
        ++ms;
        while ( rc == USBH_SUCCESS && ms )
        {
          rc = ( p_hc_dsc->hc->drv->get_frame_number )( p_hc_dsc->unit, &aframe );
          if ( aframe != pframe )
          {
            --ms;
            pframe = aframe;
          }
        }
      }
    }
  }
} /* usbh_delay */


/*
** usbh_get_string
**
** Get string descriptor using port handle.
**
** Input: port_hdl - port handle
**        idx - string index
**        lang_id - language ID
**        mlen - maximum length of str
** Output: str - where to write the string
** Return: USBH_*
*/
int usbh_get_string ( t_usbh_port_hdl port_hdl, uint16_t idx, uint16_t lang_id, uint8_t * str, uint16_t mlen )
{
  t_port_dsc * p_port_dsc;
  int          rc;

  rc = _usbh_pmgr_check( TRUE );
  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc = (t_port_dsc *)port_hdl;

    if ( ( p_port_dsc >= &( port_dsc[0] ) )
        && ( p_port_dsc < &( port_dsc[USBH_MAX_PORTS] ) ) )
    {
      psp_memset( str, 0, mlen );
      rc = usbh_get_string_dsc( p_port_dsc->ep0_hdl, idx, lang_id, str, mlen );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_get_string */


/*
** usbh_get_port_inf
**
** Get port information identified by the port handle.
**
** Input: port_hdl - port handle
** Output: p_port_inf - where to write port information.
** Return: USBH_SUCCESS / USBH_ERR_INVALID
*/
int usbh_get_port_inf ( t_usbh_port_hdl port_hdl, t_usbh_port_inf * p_port_inf )
{
  int          rc;
  t_port_dsc * p_port_dsc;

#if ( USBH_MAX_EXT_HUBS != 0 )
  uint8_t     pcnt;
  uint8_t     pcnt_o;
  t_ifc_dsc * p_hub_ifc_dsc;
  uint8_t     path[USBH_MAX_EXT_HUBS + 1];
#endif

  rc = _usbh_pmgr_check( TRUE );
  if ( rc == USBH_SUCCESS )
  {
    p_port_dsc = (t_port_dsc *)port_hdl;
    if ( ( p_port_dsc >= &( port_dsc[0] ) )
        && ( p_port_dsc < &( port_dsc[USBH_MAX_PORTS] ) ) )
    {
      oal_mutex_get( &usbh_mutex );

      /* Get state of the port */
      p_port_inf->state = p_port_dsc->state;
      p_port_dsc->state &= ~USBH_STATE_CHANGED;
      if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )
      {
        p_port_inf->state |= USBH_STATE_SUSPENDED;
      }

      if ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED )
      {
        /* get HC unit ID, connection speed, vendor and product ID */
        p_port_inf->hc_uid  = (uint8_t)( p_port_dsc->p_hc_dsc - hc_dsc );
        p_port_inf->speed = p_port_dsc->speed;
        p_port_inf->vid = p_port_dsc->vid;
        p_port_inf->pid = p_port_dsc->pid;

        if ( ( p_port_dsc->rwkup_flags & USBH_REMOTE_WKUP_SUPP ) != 0 )
        {
          p_port_inf->rwkup = 1;
        }
        else
        {
          p_port_inf->rwkup = 0;
        }

        /* get port path */
#if ( USBH_MAX_EXT_HUBS != 0 )

        /* in case of external HUB(s) get the whole chain */
        path[0] = p_port_dsc->port;
        pcnt = 1u;
        while ( p_port_dsc->p_hub_dsc )
        {
          rc = _usbh_decode_ifc_hdl( p_port_dsc->p_hub_dsc->ifc_hdl, &p_port_dsc, &p_hub_ifc_dsc );
          if ( rc != USBH_SUCCESS )
          {
            break;
          }

          path[pcnt] = p_port_dsc->port;
          ++pcnt;
        }

        p_port_inf->path_len = pcnt;
        pcnt_o = pcnt;

        /* reverse the order to start with port number in the root HUB */
        while ( pcnt )
        {
          p_port_inf->path[pcnt_o - pcnt] = path[pcnt - 1u];
          --pcnt;
        }

#else   /* if ( USBH_MAX_EXT_HUBS != 0 ) */

        /* If no external HUB is allowed the path will only have one element which is */
        /* the port number of the root HUB the device is connected to. */
        p_port_inf->path[0] = p_port_dsc->port;
        p_port_inf->path_len = 1u;
#endif  /* if ( USBH_MAX_EXT_HUBS != 0 ) */
      }

      oal_mutex_put( &usbh_mutex );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_get_port_inf */


/*
** usbh_get_port_inf_port
**
** Get port information identified by host controller ID and port path.
**
** Input: id       - host controller ID
**        p_path   - path to the port
**        path_len - no. entries in the path
** Output: p_port_inf - where to write port information.
** Return: USBH_SUCCESS / USBH_ERR_INVALID
*/
int usbh_get_port_inf_port ( uint8_t id, uint8_t * p_path, uint8_t path_len, t_usbh_port_inf * p_port_inf )
{
  int          rc;
  t_hc_dsc   * p_hc_dsc;
  t_port_dsc * p_port_dsc;
  uint8_t      port;

#if ( USBH_MAX_EXT_HUBS != 0 )
  t_hub_dsc * p_hub_dsc;
  uint8_t     path_pos;
#endif

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    if ( path_len == 0u )
    {
      rc = USBH_ERR_INVALID;
    }
  }

  if ( rc == USBH_SUCCESS )
  {
    p_hc_dsc = &( hc_dsc[id] );
    p_port_dsc = NULL;
    port = 0u;

    oal_mutex_get( &usbh_mutex );

#if ( USBH_MAX_EXT_HUBS != 0 )
    path_pos = 0u;
    p_hub_dsc = NULL;
    while ( ( path_pos < path_len )     /* go through the path */
           && ( rc == USBH_SUCCESS ) )
    {
      /* search for the current port in the port array */
      for ( port = 0u ; port < USBH_MAX_PORTS ; port++ )
      {
        p_port_dsc = &( port_dsc[port] );
        if ( ( ( p_port_dsc->p_hc_dsc ) == p_hc_dsc )               /* matching host controller, */
            && ( ( p_port_dsc->p_hub_dsc ) == p_hub_dsc )           /* and HUB */
            && ( ( p_port_dsc->port ) == *( p_path + path_pos ) ) ) /* and port */
        {
          break;  /* path element found */
        }
      }

      if ( port == USBH_MAX_PORTS )  /* no device attached to the port described by the path */
      {                              /* or path is incorrect */
        rc = USBH_ERR_INVALID;
      }
      else                                     /* device attached to the port */
      {
        p_hub_dsc = p_port_dsc->p_loc_hub_dsc; /* save pointer of HUB descriptor */
        ++path_pos;                            /* and step to the next element */
      }
    }

#else /* if ( USBH_MAX_EXT_HUBS != 0 ) */

    /* if external HUB-s are not allowed, then search for the port based on the HC */
    for ( port = 0u ; port < USBH_MAX_PORTS ; port++ )
    {
      p_port_dsc = &( port_dsc[port] );
      if ( ( ( p_port_dsc->p_hc_dsc ) == p_hc_dsc )
          && ( ( p_port_dsc->port ) == *p_path ) )
      {
        break;
      }
    }

    if ( port == USBH_MAX_PORTS )  /* port not found */
    {
      rc = USBH_ERR_INVALID;
    }

#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */

    if ( rc == USBH_SUCCESS )
    {
      /* Get state of the port */
      p_port_inf->state = p_port_dsc->state;
      p_port_dsc->state &= ~USBH_STATE_CHANGED;
      if ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u )
      {
        p_port_inf->state |= USBH_STATE_SUSPENDED;
      }

      if ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED )
      {
        /* get HC unit ID, connection speed, vendor and product ID */
        p_port_inf->hc_uid  = (uint8_t)( p_port_dsc->p_hc_dsc - hc_dsc );
        p_port_inf->speed = p_port_dsc->speed;
        p_port_inf->vid = p_port_dsc->vid;
        p_port_inf->pid = p_port_dsc->pid;

        if ( ( p_port_dsc->rwkup_flags & USBH_REMOTE_WKUP_SUPP ) != 0 )
        {
          p_port_inf->rwkup = 1;
        }
        else
        {
          p_port_inf->rwkup = 0;
        }
      }

      p_port_inf->hc_uid = id;
      p_port_inf->path_len = path_len;
      psp_memcpy( &( p_port_inf->path[0] ), &( p_path[0] ), path_len );
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_get_port_inf_port */


/******************************************************************************/
/************************** Transfer functions ********************************/
/******************************************************************************/


/*
** _usbh_pending_start
**
** Start pending transfers
**
** Input: p_hc_dsc - pointer to HC descriptor
*/
static void _usbh_pending_start ( t_hc_dsc * p_hc_dsc )
{
  int               rc;
  t_usbh_transfer * auht;
  t_usbh_transfer * nuht;
  t_usbh_transfer * puht;
  t_port_dsc      * p_port_dsc;
  uint16_t          t_deph;

  puht = NULL;
  auht = p_hc_dsc->pd_fuht;
  while ( ( ( p_hc_dsc->pd_fuht ) != NULL )
         && ( auht != NULL ) )  /* go through all pending transfers */
  {                             /* and try to start all */
    nuht = auht->pd_nuht;

    if ( _usbh_decode_ep_hdl( auht->eph, &p_port_dsc, &t_deph ) == USBH_SUCCESS )
    {
      if ( ( ( p_port_dsc->state ) & ( USBH_STATE_CONNECTED | USBH_STATE_SUSPENDED ) )
          == USBH_STATE_CONNECTED )
      {
        rc = ( p_hc_dsc->hc->drv->transfer_start )( auht );
        if ( rc != USBH_ERR_TRANSFER_FULL )
        {
          /* remove transfer from pending queue */
          if ( p_hc_dsc->pd_fuht == auht )
          {
            p_hc_dsc->pd_fuht = auht->pd_nuht;
          }
          else
          {
            puht->pd_nuht = auht->pd_nuht;
          }

          /* add transfer to the active queue */
          _usbh_transfer_add( p_hc_dsc, auht );

          if ( rc != USBH_SUCCESS )
          {
            auht->rc = rc;

            _usbh_transfer_close( p_hc_dsc, auht, TRUE );

            /* restart processing the queue because during transfer close */
            /* items could have been removed/added to the queue */
            auht = NULL;
            nuht = p_hc_dsc->pd_fuht;
          }

#if ( USBH_TIMEOUT_CHECK_INTERVAL > 0 )
          else                                   /* transfer started successfully */
          {
            usbh_transfer_timeout_reset( auht ); /* start and reset timer */
          }
#endif
        }
      }
    }

    puht = auht;
    auht = nuht;
  }
} /* _usbh_pending_start */


/*
** _usbh_pending_add
**
** Add pending transfer.
**
** Input: p_port_dsc - pointer to port descriptor
**        uht - transfer to add
*/
static void _usbh_pending_add ( t_hc_dsc * p_hc_dsc
                               , t_usbh_transfer * uht )
{
  t_usbh_transfer * auht;

  if ( ( ( p_hc_dsc->state ) & USBH_HC_STATE_STARTED ) != 0u )
  {
    /* add transfer to the end of the pending list */
    uht->pd_nuht = NULL;
    auht = p_hc_dsc->pd_fuht;
    if ( auht == NULL )
    {
      p_hc_dsc->pd_fuht = uht;
    }
    else
    {
      while ( ( auht->pd_nuht ) != NULL )
      {
        auht = auht->pd_nuht;
      }

      auht->pd_nuht = uht;
    }

#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
    if ( ( uht->stimeout ) != USBH_TIMEOUT_DISABLED )
    {
      uht->stimeout = USBH_TIMEOUT_STOPPED;
    }

#endif
  }
} /* _usbh_pending_add */


/*
** _usbh_pending_remove
**
** Remove all pending transfers and set removed return code
**
** Input: p_port_dsc - pointer to port descriptor
*/
static void _usbh_pending_remove ( t_port_dsc * p_port_dsc )
{
  t_usbh_transfer * auht;
  t_usbh_transfer * puht;
  t_hc_dsc        * p_hc_dsc;

  p_hc_dsc = p_port_dsc->p_hc_dsc;
  puht = NULL;
  auht = p_hc_dsc->pd_fuht;
  while ( auht != NULL )         /* go through all pending transfers */
  {
    if ( p_port_dsc == ( port_dsc + EPH_PORT_IDX_GET( auht->eph ) ) )
    {
      if ( p_hc_dsc->pd_fuht == auht )
      {
        p_hc_dsc->pd_fuht = auht->pd_nuht;
      }
      else
      {
        puht->pd_nuht = auht->pd_nuht;
      }

      auht->rc = USBH_ERR_REMOVED;
      _usbh_transfer_close( p_hc_dsc, auht, TRUE );

      /* restart processing the queue because during transfer close */
      /* items could have been removed/added to the queue */
      puht = NULL;
      auht = p_hc_dsc->pd_fuht;
    }
    else
    {
      puht = auht;
      auht = auht->pd_nuht;
    }
  }
} /* _usbh_pending_remove */


/*
** Add transfer to active chain
*/
static void _usbh_transfer_add ( t_hc_dsc * p_hc_dsc
                                , t_usbh_transfer * uht )
{
  if ( ( ( p_hc_dsc->state ) & USBH_HC_STATE_STARTED ) != 0u )
  {
    uht->tr_nuht = p_hc_dsc->tr_fuht;
    p_hc_dsc->tr_fuht = uht;
  }
}


/*
** Remove transfer from the active chain
*/
static void _usbh_transfer_remove ( t_hc_dsc * p_hc_dsc
                                   , t_usbh_transfer * uht )
{
  t_usbh_transfer * puht;
  t_usbh_transfer * auht;

  puht = NULL;
  auht = p_hc_dsc->tr_fuht;
  while ( ( auht != NULL )
         && ( auht != uht ) )
  {
    puht = auht;
    auht = auht->tr_nuht;
  }

  if ( auht )
  {
    if ( puht )
    {
      puht->tr_nuht = auht->tr_nuht;
    }
    else
    {
      p_hc_dsc->tr_fuht = auht->tr_nuht;
    }

    auht->tr_nuht = NULL;
  }
} /* _usbh_transfer_remove */


/*
** Timeout reset request for a transfer
*/
void usbh_transfer_timeout_reset ( t_usbh_transfer * uht )
{
  (void)uht;
#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
  if ( ( uht->stimeout ) != USBH_TIMEOUT_DISABLED )
  {
    uht->stimeout = USBH_TIMEOUT_RESET_REQ;
  }

#endif
}


/*
** _usbh_transfer_close
**
** Close transfer. Remove from active transfer lisr, send event and do callback
** if required.
**
** Input: p_hc_dsc - pointer to HC
**        uht      - pointer to transfer
**        b_lock   - need to lock global mutex after releasing it
*/
static void _usbh_transfer_close ( t_hc_dsc * p_hc_dsc
                                  , t_usbh_transfer * uht
                                  , uint8_t b_lock )
{
  _usbh_transfer_remove( p_hc_dsc, uht );

  oal_mutex_put( &usbh_mutex );

  /* execute callback first because if an event is required as well it might happen that contents */
  /* of uht becomes corrupted in case this function is called from a lower priority task than the */
  /* one waiting for the event and uht is on the stack of the task executing the transfer. */
  if ( ( uht->cb_fn ) != NULL )
  {
    ( uht->cb_fn )( uht->cb_param, uht->rc );
  }

  /* set event if needed */
  if ( uht->p_event )
  {
    (void)oal_event_set( uht->p_event, OAL_EVENT_FLAG, uht->task_id );
  }

  /* lock mutex if requested */
  if ( b_lock == TRUE )
  {
    oal_mutex_get( &usbh_mutex );
  }
} /* _usbh_transfer_close */


/*
** _usbh_transfer_start
**
** Start a transfer, if transfer is full then puts it in pending queue.
**
** Input: p_port_dsc - pointer to port descriptor
**        uht - transfer descriptor
** Return: USBH_...
*/
static int _usbh_transfer_start ( t_hc_dsc * p_hc_dsc
                                 , t_port_dsc * p_port_dsc
                                 , t_usbh_transfer * uht )
{
  int      rc;
  uint8_t  suspended;

  rc = USBH_SUCCESS;

  suspended = (uint8_t)( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED );
  if ( suspended == 0u )
  {
    rc = ( p_hc_dsc->hc->drv->transfer_start )( uht );  /* start transfer */
  }

  /* add transfer to the pending queue if the port is in suspended state */
  /* or no more transfers can be accepeted */
  if ( ( suspended != 0u ) || ( rc == USBH_ERR_TRANSFER_FULL ) )
  {
    /* if the port is in suspended state and the transfer is blocking then */
    /* don't add it to the pending queue */
    if ( ( suspended != 0u ) && ( uht->mode == USBH_MODE_BLOCK ) )
    {
      rc = USBH_ERR_SUSPENDED;
    }
    else
    {
      /* remove from active transfer list and add transfer to pending list */
      _usbh_transfer_remove( p_hc_dsc, uht );
      _usbh_pending_add( p_hc_dsc, uht );

      /* start pending transfers because in the meantime the last transaction */
      /* could have been finished, meaning that usbh_transfer_end() cannot */
      /* start the recently added pending transfer */
      _usbh_pending_start( p_hc_dsc );

      rc = USBH_SUCCESS;
    }
  }

#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
  else
  {
    if ( rc == USBH_SUCCESS )              /* transfer started successfully */
    {
      usbh_transfer_timeout_reset( uht );  /* start and reset timer */
    }
  }
#endif

  return rc;
} /* _usbh_transfer_start */


/*
** usbh_transfer_end
**
** This function needs to be called always by a host controller driver
** when a transfer is finished.
*/
void usbh_transfer_end ( t_usbh_transfer * uht )
{
  t_hc_dsc   * p_hc_dsc;
  t_port_dsc * p_port_dsc;
  uint8_t      b_finished;
  int          rc;

  b_finished = TRUE;

  oal_mutex_get( &usbh_mutex );

  /* get port/HC descriptors */
  p_port_dsc = port_dsc + EPH_PORT_IDX_GET( uht->eph );
  p_hc_dsc = p_port_dsc->p_hc_dsc;

  if ( uht->rc == USBH_SUCCESS )
  {
    if ( uht->csize != uht->size )      /* need to continue transfer */
    {
      if ( ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED ) != 0u )
      {
        uht->toggle = USBH_TOGGLE_PRESERVE;                     /* preserve toggle if transfer continues */
        rc = _usbh_transfer_start( p_hc_dsc, p_port_dsc, uht ); /* start transfer */
        if ( rc == USBH_SUCCESS )
        {
          b_finished = FALSE;
        }
        else
        {
          uht->rc = rc;
        }
      }
      else
      {
        uht->rc = USBH_ERR_REMOVED;
      }
    }
  }
  else
  {
    /* if transfer finished with error and the port has been suspended in the meantime */
    /* then add transfer to the pending list to be able to retry when the port is resumed. */
    if ( ( uht->rc == USBH_ERR_TRANSFER )
        && ( ( ( p_port_dsc->state ) & USBH_STATE_SUSPENDED ) != 0u ) )
    {
      if ( uht->mode == USBH_MODE_BLOCK )
      {
        rc = USBH_ERR_SUSPENDED;
      }
      else
      {
        /* remove from active transfer list and add transfer to pending list */
        _usbh_transfer_remove( p_hc_dsc, uht );
        _usbh_pending_add( p_hc_dsc, uht );
        b_finished = FALSE;
      }
    }
  }

  if ( b_finished == TRUE )  /* transfer is finished */
  {
    _usbh_pending_start( p_hc_dsc );              /* start pending transfers */
    _usbh_transfer_close( p_hc_dsc, uht, FALSE ); /* then close transfer */
  }
  else
  {
    oal_mutex_put( &usbh_mutex );
  }
} /* usbh_transfer_end */


/*
** usbh_transfer
** Do a USB transfer
**
** Input: uht - transfer descriptor
**        mode - USBH_MODE_BLOCK / USBH_MODE_NON_BLOCK
** Return: USBH_...
*/
int usbh_transfer ( t_usbh_transfer * uht, uint8_t mode )
{
  int                rc;
  t_hc_dsc         * p_hc_dsc;
  t_port_dsc       * p_port_dsc;
  oal_event_flags_t  flags;
  uint16_t           deph;

  if ( mode == USBH_MODE_BLOCK )
  {
    if ( ( uht->p_event == NULL ) || ( uht->p_event == &block_event ) )
    {                                       /* need to use global event */
      oal_mutex_get( &block_event_mutex );  /* get mutex for the event to avoid concurrent use */
      uht->p_event = &block_event;          /* assign global event */
    }
  }

  oal_mutex_get( &usbh_mutex );

  rc = _usbh_decode_ep_hdl( uht->eph, &p_port_dsc, &deph );
  if ( rc == USBH_SUCCESS )
  {
    if ( ( ( p_port_dsc->state ) & USBH_STATE_CONNECTED ) == 0u )
    {
      rc = USBH_ERR_REMOVED;
    }
  }

  if ( rc == USBH_SUCCESS )
  {
    p_hc_dsc = p_port_dsc->p_hc_dsc;

    uht->unit = p_hc_dsc->unit;
    uht->hc_eph = deph;
    uht->csize = 0;
    uht->rc = USBH_PENDING;
    uht->mode = mode;
    uht->pd_nuht = NULL;                          /* clear transfer's next pending element */

    if ( uht->p_event )
    {
      uht->task_id = oal_task_get_id();           /* if event is requested then get task ID */
    }

#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
    if ( uht->timeout != USBH_WAIT_FOREVER )      /* add to timeout list */
    {
      uht->timeout += USBH_TIMEOUT_CHECK_INTERVAL;
      uht->ctimeout = uht->timeout;
      uht->stimeout = USBH_TIMEOUT_STOPPED;
    }
    else
    {
      uht->stimeout = USBH_TIMEOUT_DISABLED;
    }

#endif

    _usbh_transfer_add( p_hc_dsc, uht );

    rc = _usbh_transfer_start( p_hc_dsc, p_port_dsc, uht ); /* start the transfer */
    if ( rc != USBH_SUCCESS )
    {
      uht->rc = rc;                               /* set error code for the transfer */
      _usbh_transfer_remove( p_hc_dsc, uht );
    }
    else
    {
      if ( mode == USBH_MODE_BLOCK )
      {                                             /* if succeded or transfer is full */
        oal_mutex_put( &usbh_mutex );

#if OAL_TASK_POLL_MODE
        while ( oal_event_get( uht->p_event, OAL_EVENT_FLAG, &flags, OAL_WAIT_FOREVER ) != OAL_SUCCESS )
        {
          usbh_transfer_task();
        }

#else
        (void)oal_event_get( uht->p_event, OAL_EVENT_FLAG, &flags, OAL_WAIT_FOREVER );
#endif

        oal_mutex_get( &usbh_mutex );

        rc = uht->rc;                               /* set return code */
      }
    }
  }

  oal_mutex_put( &usbh_mutex );

  if ( mode == USBH_MODE_BLOCK )
  {
    if ( uht->p_event == &block_event )
    {
      oal_mutex_put( &block_event_mutex );  /* release global event mutex if it was used */
    }
  }

  return rc;
} /* usbh_transfer */


/*
** usbh_transfer_status
** Check USB transfer status
**
** Input: uht - transfer descriptor
** Return: USBH_...
*/
int usbh_transfer_status ( t_usbh_transfer * uht )
{
#if OAL_TASK_POLL_MODE
  usbh_transfer_task();
#endif
  return uht->rc;
}


/*
** Receive control packet. Transfers in this function will always use the common block_event.
**
** INPUT: eph - endpoint handle
**        setup_data - pointer to setup data
**        buffer - pointer to store incoming data
**        length - length of requested data
** OUTPUT: rlength - received size
** RETURN: USBH_....
*/
int usbh_receive_control_b ( t_usbh_ep_hdl eph, uint8_t * setup_data, uint8_t * buffer, uint32_t length, uint32_t * rlength )
{
  t_usbh_transfer  uht;
  int              rc;

  oal_mutex_get( &control_mutex );

  /* setup transaction. */
  uht.eph = eph;
  uht.dir = USBH_DIR_SETUP;
  uht.toggle = USBH_TOGGLE_0;
  uht.buf = setup_data;
  uht.size = 8;
  uht.timeout = USBH_TIMEOUT_CONTROL_NODATA;
  uht.cb_fn = NULL;
  uht.p_event = NULL;
  rc = usbh_transfer( &uht, USBH_MODE_BLOCK );
  if ( length && ( rc == USBH_SUCCESS ) )
  {
    /* data transactions */
    uht.dir = USBH_DIR_IN;
    uht.toggle = USBH_TOGGLE_1;
    uht.buf = buffer;
    uht.size = length;
    uht.timeout = USBH_TIMEOUT_CONTROL_IN;
    rc = usbh_transfer( &uht, USBH_MODE_BLOCK );
    if ( rlength )
    {
      *rlength = uht.csize;
    }
  }

  /* status change */
  if ( ( rc == USBH_SUCCESS ) || ( rc == USBH_SHORT_PACKET ) )
  {
    uht.dir = USBH_DIR_OUT;
    uht.toggle = USBH_TOGGLE_1;
    uht.buf = NULL;
    uht.size = 0;
    uht.timeout = USBH_TIMEOUT_CONTROL_NODATA;
    rc = usbh_transfer( &uht, USBH_MODE_BLOCK );
  }

  oal_mutex_put( &control_mutex );

  return rc;
} /* usbh_receive_control_b */


/*
** Send control packet. Transfers in this function will always use the common block_event.
**
** INPUT: eph - endpoint handle
**        setup_data - pointer to setup data
**        buffer - buffer to send
**        length - length of data to send
** OUTPUT: slength - sent size
** RETURN: USBH_....
*/
int usbh_send_control_b ( t_usbh_ep_hdl eph, uint8_t * setup_data, uint8_t * buffer, uint32_t length, uint32_t * slength )
{
  t_usbh_transfer  uht;
  int              rc;

  oal_mutex_get( &control_mutex );

  /* setup transaction. */
  uht.eph = eph;
  uht.dir = USBH_DIR_SETUP;
  uht.toggle = USBH_TOGGLE_0;
  uht.buf = setup_data;
  uht.size = 8;
  uht.timeout = USBH_TIMEOUT_CONTROL_NODATA;
  uht.cb_fn = NULL;
  uht.p_event = NULL;
  rc = usbh_transfer( &uht, USBH_MODE_BLOCK );
  if ( length && ( rc == USBH_SUCCESS ) )
  {
    /* data transactions */
    uht.dir = USBH_DIR_OUT;
    uht.toggle = USBH_TOGGLE_1;
    uht.buf = buffer;
    uht.size = length;
    uht.timeout = USBH_TIMEOUT_CONTROL_OUT;
    rc = usbh_transfer( &uht, USBH_MODE_BLOCK );
    if ( slength )
    {
      *slength = uht.csize;
    }
  }

  /* status change */
  if ( rc == USBH_SUCCESS )
  {
    uht.dir = USBH_DIR_IN;
    uht.toggle = USBH_TOGGLE_1;
    uht.buf = NULL;
    uht.size = 0;
    uht.timeout = USBH_TIMEOUT_CONTROL_NODATA;
    rc = usbh_transfer( &uht, USBH_MODE_BLOCK );
  }

  oal_mutex_put( &control_mutex );

  return rc;
} /* usbh_send_control_b */


/*
** usbh_transfer_task
** In case of polled mode this function will call the transfer task of all
** registered host controllers and the timeout task.
*/
#if OAL_TASK_POLL_MODE
void usbh_transfer_task ( void )
{
  uint8_t  id;

  for ( id = 0 ; id < USBH_MAX_HOST_CONTROLLERS ; id++ )
  {
    if ( ( hc_dsc[id].state & USBH_HC_STATE_STARTED ) != 0u )
    {
      ( hc_dsc[id].hc->drv->transfer_task )( hc_dsc[id].unit );
    }
  }

  usbh_pmgr_task_fn();
}
#endif /* if OAL_TASK_POLL_MODE */



/******************************************************************************/
/**************************** Init functions **********************************/
/******************************************************************************/


/*
** Register enumeration failed callback function
** Input: cb - pointer to the callback function
** Return: USBH_SUCCESS
*/
int usbh_register_enum_failed_cb ( t_usbh_enum_failed_cb p_cb )
{
  int  rc;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );
    p_enum_failed_cb = p_cb;
    oal_mutex_put( &usbh_mutex );
  }

  return rc;
}


/*
** Register configuration select callback function
** Input: cb - pointer to the callback function
** Return: USBH_SUCCESS
*/
int usbh_register_config_select_cb ( t_usbh_config_select_cb p_cb )
{
  int  rc;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );
    p_config_select_cb = p_cb;
    oal_mutex_put( &usbh_mutex );
  }

  return rc;
}


/*
** Install new class driver
** Input: cd - Class driver information
** Return: USBH_SUCCESS / USBH_ERR_NOT_AVAILABLE
*/
int usbh_add_cd ( const t_usbh_cd * cd )
{
  int       rc;
  uint16_t  i;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    for ( i = 0u
         ; ( i < USBH_MAX_CLASS_DRIVERS ) && ( cd_dsc[i] != NULL )
         ; i++ )
    {
    }

    if ( i < USBH_MAX_CLASS_DRIVERS )
    {
      cd_dsc[i] = (t_usbh_cd *)cd;
    }
    else
    {
      rc = USBH_ERR_NOT_AVAILABLE;
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_add_cd */


/*
** Delete class driver
** Input: cd - Class driver information
** Return: USBH_SUCCESS / USBH_ERR_NOT_AVAILABLE
*/
int usbh_delete_cd ( const t_usbh_cd * cd )
{
  int       rc;
  uint16_t  i;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    for ( i = 0u
         ; ( i < USBH_MAX_CLASS_DRIVERS ) && ( cd_dsc[i] != cd )
         ; i++ )
    {
    }

    if ( i < USBH_MAX_CLASS_DRIVERS )
    {
      cd_dsc[i] = NULL;
    }
    else
    {
      rc = USBH_ERR_NOT_AVAILABLE;
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_delete_cd */


/*
** Register HUB driver
** INPUT: ifc_hdl - interface handle
**        hub - HUB
** RETURN: pointer or NULL if no more entries available
** NOTE: Mutex protection is not required because this function
*        can only be called from the port manager task.
*/
#if ( USBH_MAX_EXT_HUBS != 0 )
t_usbh_hub_hdl usbh_add_hub ( t_usbh_ifc_hdl ifc_hdl, t_usbh_hub * hub )
{
  t_usbh_hub_hdl  rc;
  t_port_dsc    * p_hub_port_dsc;
  t_ifc_dsc     * p_hub_ifc_dsc;
  uint16_t        i;

  rc = NULL;
  for ( i = 0u
       ; ( i < USBH_MAX_EXT_HUBS ) && ( hub_dsc[i].hub != NULL )
       ; i++ )
  {
  }

  if ( i < USBH_MAX_EXT_HUBS )
  {
    p_hub_port_dsc = NULL;
    p_hub_ifc_dsc = NULL;
    if ( _usbh_decode_ifc_hdl( ifc_hdl, &p_hub_port_dsc, &p_hub_ifc_dsc ) == USBH_SUCCESS )
    {
      p_hub_port_dsc->p_loc_hub_dsc = &( hub_dsc[i] );
      hub_dsc[i].ifc_hdl = ifc_hdl;
      hub_dsc[i].hub = hub;
      rc = &hub_dsc[i];
    }
  }

  return rc;
} /* usbh_add_hub */
#endif /* if ( USBH_MAX_EXT_HUBS != 0 ) */


/*
** Delete a registered HUB driver
** INPUT: hub_hdl - HUB handle
** RETURN: USBH_SUCCESS
**         USBH_ERROR - if deletion of any of the previously attached
**                      devices to the HUB failed.
** NOTE: Mutex protection is not required because this function
*        can only be called from the port manager task.
*/
#if ( USBH_MAX_EXT_HUBS != 0 )
int usbh_delete_hub ( t_usbh_hub_hdl hub_hdl )
{
  t_hub_dsc * p_hub_dsc;

  p_hub_dsc = (t_hub_dsc *)hub_hdl;
  p_hub_dsc->ifc_hdl = 0u;
  p_hub_dsc->hub = NULL;

  return USBH_SUCCESS;
}
#endif


/*
** usbh_hc_init
** Host controller init
** Input: id - HC ID number
**        hc - host controller descriptor structure
**        unit - unit number
** Return: USBH_...
*/
int usbh_hc_init ( uint8_t id, void * hc, t_usbh_unit_id unit )
{
  int         rc;
  t_usbh_hc * _hc;
  uint16_t    i;
  uint8_t     b_found;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    oal_mutex_get( &usbh_mutex );

    b_found = FALSE;
    _hc = (t_usbh_hc *)hc;
    for ( i = 0 ; i < USBH_MAX_HOST_CONTROLLERS ; i++ )
    {
      if ( ( hc_dsc[i].hc != NULL )
          && ( hc_dsc[i].hc == _hc )
          && ( hc_dsc[i].unit == unit ) )
      {
        if ( i == id )
        {
          b_found = TRUE;
        }

        break;
      }
    }

    if ( ( i == USBH_MAX_HOST_CONTROLLERS ) || ( b_found == TRUE ) )
    {
      if ( id < USBH_MAX_HOST_CONTROLLERS )
      {
        hc_dsc[id].pd_fuht = NULL;
#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
        hc_dsc[id].tr_fuht = NULL;
#endif
        hc_dsc[id].hc = _hc;
        hc_dsc[id].unit = unit;
        psp_memset( hc_dsc[id].daddr2port_dsc, 0, sizeof( hc_dsc[id].daddr2port_dsc ) );
        if ( _hc->drv->init )
        {
          rc = ( _hc->drv->init )( unit );
        }
        else
        {
          rc = USBH_SUCCESS;
        }
      }
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }

    oal_mutex_put( &usbh_mutex );
  }

  return rc;
} /* usbh_hc_init */


/*
** usbh_hc_start
** Start host controller
**
** Input: id - HC ID number
** Return: USBH_...
*/
int usbh_hc_start ( uint8_t id )
{
  int             rc;
  t_usbh_hc     * hc;
  t_usbh_unit_id  unit;

#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
 #if ( OAL_PREEMPTIVE == 0 )
  uint32_t  cframe;
 #endif
#endif

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    if ( ( id < USBH_MAX_HOST_CONTROLLERS )
        && ( hc_dsc[id].hc != NULL )
        && ( hc_dsc[id].state == USBH_HC_STATE_STOPPED ) )
    {
      hc = hc_dsc[id].hc;
      unit = hc_dsc[id].unit;

      oal_mutex_get( &usbh_mutex );

      hc_dsc[id].state = USBH_HC_STATE_STARTED;  /* set started state here, if ISR is enabled from start and it schedules */
      if ( hc->drv->start )
      {
        rc = ( hc->drv->start )( unit );         /* usbh_pmgr_task immediatelly then it can only scan the HUB if HC is started */
      }


      if ( rc != USBH_SUCCESS )
      {
        hc_dsc[id].state = USBH_HC_STATE_STOPPED;
      }

#if ( USBH_TIMEOUT_CHECK_INTERVAL != 0 )
 #if ( OAL_PREEMPTIVE == 0 )
      else
      {
        (void)( hc_dsc[id].hc->drv->get_frame_number )( hc_dsc[id].unit, &cframe );
        hc_dsc[id].cframe = (uint8_t)cframe;
      }
 #endif
#endif


      oal_mutex_put( &usbh_mutex );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_hc_start */


/*
** usbh_hc_stop
** Stop host controller
**
** Input: id - HC ID number
** Return: USBH_...
*/
int usbh_hc_stop ( uint8_t id )
{
  int        rc;
  t_hc_dsc * p_hc_dsc;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    p_hc_dsc = &( hc_dsc[id] );

    rc = _usbh_pmgr_request( p_hc_dsc, USBH_HC_REQ_STOP, NULL, 0 );
    if ( rc == USBH_SUCCESS )
    {
      oal_mutex_get( &usbh_mutex );

      if ( ( p_hc_dsc->state ) != USBH_HC_STATE_STOPPED )
      {
        rc = USBH_ERROR;
      }

      oal_mutex_put( &usbh_mutex );
    }
  }

  return rc;
} /* usbh_hc_stop */


/*
** usbh_hc_delete
** Delete host controller
**
** Input: id - HC ID number
** Return: USBH_...
*/
int usbh_hc_delete ( uint8_t id )
{
  int             rc;
  t_usbh_hc     * hc;
  t_usbh_unit_id  unit;

  rc = _usbh_pmgr_check( FALSE );
  if ( rc == USBH_SUCCESS )
  {
    if ( ( id < USBH_MAX_HOST_CONTROLLERS )
        && ( hc_dsc[id].hc != NULL ) )
    {
      hc = hc_dsc[id].hc;
      unit = hc_dsc[id].unit;

      oal_mutex_get( &usbh_mutex );

      if ( hc->drv->delete )
      {
        rc = ( hc->drv->delete )( unit );
      }

      oal_mutex_put( &usbh_mutex );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_hc_delete */


/*
** usbh_init
** Initialize port manager
**
** Return: USBH_...
*/
int usbh_init ( void )
{
  int       rc;
  int       rc_m_b;     /* block event mutex */
  int       rc_e_b;     /* block event */
  int       rc_m_cr;    /* caller request event mutex */
  int       rc_e_cr;    /* caller request event */
  int       rc_m_u;     /* general mutex */
  int       rc_m_c;     /* control mutex */
  int       rc_e_p;     /* pmgr event */
  int       rc_t_p;     /* pmgr task */
  int       rc_e_pr;    /* pmgr request event */
  int       rc_t_pr;    /* pmgr request task */
  uint16_t  i;
  uint16_t  j;

  rc = USBH_ERR_RESOURCE;
  rc_m_b = OAL_ERROR;
  rc_e_b = OAL_ERROR;
  rc_m_cr = OAL_ERROR;
  rc_e_cr = OAL_ERROR;
  rc_m_u = OAL_ERROR;
  rc_m_c = OAL_ERROR;
  rc_e_p = OAL_ERROR;
  rc_t_p = OAL_ERROR;
  rc_e_pr = OAL_ERROR;
  rc_t_pr = OAL_ERROR;

  p_config_select_cb = NULL;
#if ( USBH_MAX_EXT_HUBS != 0 )
  psp_memset( hub_dsc, 0, sizeof( hub_dsc ) );
#endif
  psp_memset( cd_dsc, 0, sizeof( cd_dsc ) );
  psp_memset( port_dsc, 0, sizeof( port_dsc ) );
  psp_memset( hc_dsc, 0, sizeof( hc_dsc ) );
  for ( i = 0u ; i < USBH_MAX_PORTS ; i++ )
  {
    port_dsc[i].state = USBH_STATE_FREE;
    port_dsc[i].mount_count = i + 1u;
    port_dsc[i].test_mode = USBH_TEST_MODE_OFF;

    for ( j = 0u ; j < USBH_MAX_INTERFACE_PER_DEVICE ; j++ )
    {
      port_dsc[i].ifc_dsc[j].state = USBH_STATE_FREE;
      port_dsc[i].ifc_dsc[j].dev_hdl = USBH_DEV_HDL_INVALID;
    }
  }

  mount_count = USBH_MAX_PORTS + 1u;

  rc_m_b = oal_mutex_create( &block_event_mutex );
  if ( rc_m_b == OAL_SUCCESS )
  {
    rc_e_b = oal_event_create( &block_event );
  }

  if ( rc_e_b == OAL_SUCCESS )
  {
    rc_m_cr = oal_mutex_create( &creq_event_mutex );
  }

  if ( rc_m_cr == OAL_SUCCESS )
  {
    rc_e_cr = oal_event_create( &creq_event );
  }

  if ( rc_e_cr == OAL_SUCCESS )
  {
    rc_m_u = oal_mutex_create( &usbh_mutex );
  }

  if ( rc_m_u == OAL_SUCCESS )
  {
    rc_m_c = oal_mutex_create( &control_mutex );
  }

  if ( rc_m_c == OAL_SUCCESS )
  {
    rc_e_p = oal_event_create( &usbh_pmgr_event );
  }

  if ( rc_e_p == OAL_SUCCESS )
  {
    rc_t_p = oal_task_create( &usbh_pmgr_task_tcb
                             , &usbh_pmgr_task_fn_dsc
                             , &usbh_pmgr_task_id );
  }

  if ( rc_t_p == OAL_SUCCESS )
  {
    rc_e_pr = oal_event_create( &usbh_pmgr_req_event );
  }

  if ( rc_e_pr == OAL_SUCCESS )
  {
    rc_t_pr = oal_task_create( &usbh_pmgr_req_task_tcb
                              , &usbh_pmgr_req_task_fn_dsc
                              , &usbh_pmgr_req_task_id );
  }

  if ( rc_t_pr == USBH_SUCCESS )
  {
    rc = USBH_SUCCESS;
  }

  if ( rc != USBH_SUCCESS )
  {
    if ( rc_t_pr == OAL_SUCCESS )
    {
      (void)oal_task_delete( &usbh_pmgr_req_task_tcb );
    }

    if ( rc_e_pr == OAL_SUCCESS )
    {
      (void)oal_event_delete( &usbh_pmgr_req_event );
    }

    if ( rc_t_p == OAL_SUCCESS )
    {
      (void)oal_task_delete( &usbh_pmgr_task_tcb );
    }

    if ( rc_e_p == OAL_SUCCESS )
    {
      (void)oal_event_delete( &usbh_pmgr_event );
    }

    if ( rc_m_c == OAL_SUCCESS )
    {
      (void)oal_mutex_delete( &control_mutex );
    }

    if ( rc_m_u == OAL_SUCCESS )
    {
      (void)oal_mutex_delete( &usbh_mutex );
    }

    if ( rc_e_cr == OAL_SUCCESS )
    {
      (void)oal_event_delete( &creq_event );
    }

    if ( rc_m_cr == OAL_SUCCESS )
    {
      (void)oal_mutex_delete( &creq_event_mutex );
    }

    if ( rc_e_b == OAL_SUCCESS )
    {
      (void)oal_event_delete( &block_event );
    }

    if ( rc_m_b == OAL_SUCCESS )
    {
      (void)oal_mutex_delete( &block_event_mutex );
    }
  }

  return rc;
} /* usbh_init */


/*
** usbh_start
** Start port manager
**
** Return: USBH_...
*/
int usbh_start ( void )
{
  return USBH_SUCCESS;
}


/*
** usbh_stop
** Stop port manager
**
** Return: USBH_...
*/
int usbh_stop ( void )
{
  return USBH_SUCCESS;
}


/*
** usbh_delete
** Delete port manager. It also automatically stops and deletes
** all possible host controllers.
**
** Return: USBH_...
*/
int usbh_delete ( void )
{
  int  rc = USBH_SUCCESS;

  oal_mutex_get( &block_event_mutex );
  oal_mutex_get( &creq_event_mutex );
  oal_mutex_get( &control_mutex );
  oal_mutex_get( &usbh_mutex );

  if ( oal_task_delete( &usbh_pmgr_req_task_tcb ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_task_delete( &usbh_pmgr_task_tcb ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_event_delete( &usbh_pmgr_req_event ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_event_delete( &usbh_pmgr_event ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  oal_mutex_put( &control_mutex );
  if ( oal_mutex_delete( &control_mutex ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  oal_mutex_put( &usbh_mutex );
  if ( oal_mutex_delete( &usbh_mutex ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_event_delete( &creq_event ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  oal_mutex_put( &creq_event_mutex );
  if ( oal_mutex_delete( &creq_event_mutex ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_event_delete( &block_event ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  oal_mutex_put( &block_event_mutex );
  if ( oal_mutex_delete( &block_event_mutex ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  return rc;
} /* usbh_delete */

