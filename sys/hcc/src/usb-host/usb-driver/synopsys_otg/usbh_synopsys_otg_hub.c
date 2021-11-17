/***************************************************************************
 *
 *            Copyright (c) 2009-2015 by HCC Embedded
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
#include "../../../psp/include/psp_string.h"
#include "../../../oal/oal_isr.h"
#include "usbh_synopsys_otg_hub.h"
#include "usbh_synopsys_otg.h"
#include "../../../config/config_usbh_synopsys_otg.h"
#include "../../../psp/target/usbh_synopsys_otg/psp_usbh_synopsys_otg.h"


#include "../../../version/ver_usbh_synopsys_otg.h"
#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif
#include "../../../version/ver_psp_usbh_synopsys_otg.h"
#if VER_PSP_USBH_SYNOPSYS_OTG_MAJOR != 5
 #error Incompatible PSP_USBH_SYNOPSYS version number!
#endif
#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2
 #error Incompatible OAL version number!
#endif


#define SYNOPSYS_RESET_PENA_TIMEOUT 10
#define SYNOPSYS_RESET_RETRY        10

#if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )
 #define SYNOPSYS_LS_CHCEK_TIMEOUT  10000
#endif

static uint32_t  hprt_save[SYNOPSYS_UH_HC_COUNT];
uint8_t          cstate[SYNOPSYS_UH_HC_COUNT];



/*
** Reset Synopsys core
*/
void synopsys_reset ( t_usbh_unit_id unit )
{
  /* Initiate an external module reset */
  synopsys_uh_hw_reset_start( unit );

  /* Wait to stabilize state */
  oal_task_sleep( 200 );

  /* end reset */
  synopsys_uh_hw_reset_end( unit );

  /* Wait to stabilize state */
  oal_task_sleep( 200 );

  /* Internal reset. Also resets vaiables. */
  synopsys_reset_core( unit );

  while ( HCC_R( HCC_OTG_GRSTCTL( BASE ), AHBIDL ) == 0 )
  {
  }

  /* Wait to stabilize state */
  oal_task_sleep( 100 );
} /* synopsys_reset */


/*
** enable root HUB interrupt
*/
#if OAL_INTERRUPT_ENABLE
void synopsys_uh_hub_it_enable ( t_usbh_unit_id unit )
{
  HCC_S( HCC_OTG_GINTMSK_HOST( BASE ), HPRTINT );   /* enable HPRTINT interrupt */
}
#endif


/*
** disable root HUB interrupt
*/
#if OAL_INTERRUPT_ENABLE
void synopsys_uh_hub_it_disable ( t_usbh_unit_id unit )
{
  HCC_C( HCC_OTG_GINTMSK_HOST( BASE ), HPRTINT );   /* disable HPRTINT interrupt */
}
#endif


/*
** HUB ISR handler
*/
void synopsys_uh_hub_isr ( t_usbh_unit_id unit )
{
#if OAL_INTERRUPT_ENABLE
  hprt_save[unit] = HCC_OTG_HPRT( BASE );                 /* save HPRT status */
  /* clear interrupts. For some reason PENA needs to be set to 0 in order to properly clear interrupts */
  /* if set and port was enabled, the port will become disabled. The documentation says PENA can only */
  /* be cleared by the SW in order to disable the port but not in this particular case. HW bug??? */
  HCC_OTG_HPRT( BASE ) = hprt_save[unit] & ~HCC_M( PENA );
#endif

  (void)oal_event_set_int( &usbh_pmgr_event
                          , USBH_PMGR_EVENT_FLAG
                          , usbh_pmgr_task_id );
}


/*
** Reset port
*/
int synopsys_uh_hub_port_reset ( t_usbh_unit_id unit, uint8_t port, uint8_t * speed )
{
  int       rc = USBH_SUCCESS;
  uint32_t  hprt;
  uint16_t  timeout;
  uint8_t   retry;
  uint8_t   b_do_break;

  (void)port;

  retry = 0u;
  b_do_break = FALSE;
#if OAL_INTERRUPT_ENABLE

  /* Protect the whole reset sequence from root hub interrupts. */
  synopsys_uh_hub_it_disable( unit );
  HCC_C( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif

  do
  {
    /* Port must be disabled when this function is called. If it is not, then */
    /* this is probably because of the faulty behaviour of the FS Synopsys    */
    /* core which stucks accidentally when disabling a channel during a       */
    /* transfer. Reset the core if this is the case.                          */
#if ( SYNOPSYS_UH_HS_USED )
    if ( unit != SYNOPSYS_UH_IDX_HS )
#endif
    {
      if ( ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PENA ) ) != 0u ) || ( cstate[unit] == CSTATE_RESTART ) )
      {
        synopsys_uh_hub_stop( unit );

        /* This special state will be active while the driver is in the core    */
        /* reset phase, and also after that, until core reset AND port reset    */
        /* ends. All port scans during this period will return                  */
        /* USBH_STATE_DISCONNECTED. */
        cstate[unit] = CSTATE_RESTART;
        synopsys_reset( unit );
      }
    }

    oal_task_sleep( 200 );          /* wait 200ms to stabilize power */

#if ( SYNOPSYS_UH_HS_USED )
    if ( unit == SYNOPSYS_UH_IDX_HS )
    {
 #if ( FORCE_FSLS_ON_HS && ( 0 == USE_INTERNAL_FS_PHY ) )

      /* force Host to operate in FS (even if the connected device is HS) */
      HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 0 ) | HCC_V( FSLSS, 1 );
      HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, 60000u - 1u );
 #else
      HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 0 ) | HCC_V( FSLSS, 0 );
      HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, 7500u - 1u );
 #endif
    }

#endif

    hprt = HCC_OTG_HPRT( BASE );
    hprt &= ~( HCC_M( PENA ) ); /* clear PENA */
    hprt |= HCC_M( PRST );      /* start Reset */
    /* These three bits are cleared when writing 1 into them. This should be avoided. */
    hprt &= ~( HCC_M( PCDET ) | HCC_M( PENCHNG ) | HCC_M( POCCHNG ) );

    /* Wait for AHB idle state which seems to be ideal for starting USB reset */
    while ( ( HCC_OTG_GRSTCTL( BASE ) & HCC_AHBIDL ) == 0 )
    {
    }

    HCC_OTG_HPRT( BASE ) = hprt;         /* write the register now */
    oal_task_sleep( 20 );                /* wait 20ms */
    HCC_C( HCC_OTG_HPRT( BASE ), PRST ); /* end Reset */

    timeout = 0u;
    while ( !( ( HCC_OTG_HPRT( BASE ) & HCC_M( PENA ) ) && ( synopsys_uh_connected( unit ) ) ) )  /* wait for port to be enabled */
    {
      /* PENA bit must be set after port reset. The timeout is for just in case. */
      oal_task_sleep( 1 );
      ++timeout;
      if ( timeout == SYNOPSYS_RESET_PENA_TIMEOUT )
      {
        break;
      }
    }

#if ( SYNOPSYS_UH_FS_USED )
    if ( unit == SYNOPSYS_UH_IDX_FS )
    {
      HCC_OTG_GRXFSIZ_HOST( BASE ) = HCC_V( RXFD, RX_FIFO_SIZE_FS );
      HCC_OTG_GNPTXFSIZ_HOST( BASE ) = HCC_V( NPTXFD, NP_TX_FIFO_SIZE_FS ) | HCC_V( NPTXFSA, RX_FIFO_SIZE_FS );
      HCC_OTG_HPTXFSIZ_HOST( BASE ) = HCC_V( PTXFSIZ, P_TX_FIFO_SIZE_FS ) | HCC_V( PTXSA, ( RX_FIFO_SIZE_FS + NP_TX_FIFO_SIZE_FS ) );
    }

#endif
#if ( SYNOPSYS_UH_HS_USED )
    if ( unit == SYNOPSYS_UH_IDX_HS )
    {
      HCC_OTG_GRXFSIZ_HOST( BASE ) = HCC_V( RXFD, RX_FIFO_SIZE_HS );
      HCC_OTG_GNPTXFSIZ_HOST( BASE ) = HCC_V( NPTXFD, NP_TX_FIFO_SIZE_HS ) | HCC_V( NPTXFSA, RX_FIFO_SIZE_HS );
      HCC_OTG_HPTXFSIZ_HOST( BASE ) = HCC_V( PTXFSIZ, P_TX_FIFO_SIZE_HS ) | HCC_V( PTXSA, ( RX_FIFO_SIZE_FS + NP_TX_FIFO_SIZE_HS ) );
    }

#endif

    hprt = HCC_OTG_HPRT( BASE );
    if ( hprt & HCC_M( PENA ) )     /* port enabled (needs to be after reset) */
    {
      rc = USBH_SUCCESS;

      hprt = HCC_R( hprt, PSPD );  /* read port speed */
      if ( hprt == HCC_PSPD_HIGH )
      {
        HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 0 ) | HCC_V( FSLSS, 0 );
        HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, ( 7500u - 1u ) );

        *speed = USBH_HIGH_SPEED;
        np_ft_remain[unit] = NP_FT_REMAIN_HS_HS;

        b_do_break = TRUE;
      }
      else if ( hprt == HCC_PSPD_FULL )
      {
#if ( SYNOPSYS_UH_HS_USED && ( 0 == USE_INTERNAL_FS_PHY ) )
        if ( unit == SYNOPSYS_UH_IDX_HS )
        {
          HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 0 ) | HCC_V( FSLSS, 1 );
          HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, ( 60000u - 1u ) );
          np_ft_remain[unit] = NP_FT_REMAIN_HS_FSLS;
        }
        else
#endif
        {
          HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 1 ) | HCC_V( FSLSS, 1 );
          HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, ( 48000u - 1u ) );
          np_ft_remain[unit] = NP_FT_REMAIN_FSLS_FS;
        }

        *speed = USBH_FULL_SPEED;

        b_do_break = TRUE;
      }
      else if ( hprt == HCC_PSPD_LOW )
      {
#if ( SYNOPSYS_UH_HS_USED && ( 0 == USE_INTERNAL_FS_PHY ) )
        if ( unit == SYNOPSYS_UH_IDX_HS )
        {
          HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 0 ) | HCC_V( FSLSS, 1 );
          HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, ( 60000u - 1u ) );
          np_ft_remain[unit] = NP_FT_REMAIN_HS_FSLS;

          b_do_break = TRUE;
        }
        else
#endif
        {
          HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 2 ) | HCC_V( FSLSS, 1 );
          HCC_OTG_HFIR( BASE ) = HCC_V( FRIVL, ( 6000u - 1u ) );
          np_ft_remain[unit] = NP_FT_REMAIN_FSLS_LS;

          b_do_break = TRUE;

#if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )

          /* LS connections on a port operating using the internal FS        */
          /* transceiver fail to start occasionally. In these cases HPRT     */
          /* register reports an LS connection, SOF interrupts are generated */
          /* and the frame counter is incremented as expected, however, there*/
          /* is no change on the DP and DM lines. The PLSTS bitfield however */
          /* reflects the real level of the data lines which makes it a good */
          /* indicator of right operation after reset. As we expect the core */
          /* to generate SOFs at this point, the data lines must change in   */
          /* every frame. Treat the reset as a successful one only if this is*/
          /* the case.                                                       */

          oal_task_sleep( 20 );       /* wait some to be sure that we should */
                                      /* expect SOFs to be generated normally*/

          timeout = 0u;

          /* Wait for FTREM to change, terminate if connection event occurs  */
          /* or data lines change.                                           */
          while ( ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PCDET ) ) == 0 )
                 && ( synopsys_uh_connected( unit ) != 0 )
                 && ( timeout < SYNOPSYS_LS_CHCEK_TIMEOUT ) )
          {
            if ( HCC_R( HCC_OTG_HPRT( BASE ), PLSTS ) != 2 )
            {
              break;
            }

            ++timeout;
          }

          if ( ( timeout == SYNOPSYS_LS_CHCEK_TIMEOUT ) || (  HCC_R( HCC_OTG_HFNUM( BASE ), FRNUM ) == 0x3FFFu ) )
          {
            /* Data lines not changed, reset was not successful. */
            b_do_break = FALSE;
          }

#endif    /* if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) */
        }

        *speed = USBH_LOW_SPEED;
      }
      else
      {
        rc = USBH_ERR_REMOVED;
      }

      oal_task_sleep( 20 );       /* wait 20ms after reset */

      timeout = 0;

      if ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PCDET ) ) != 0 )
      {
        rc = USBH_ERR_REMOVED; /* as the device was diconnected during reset, we return error. */
        b_do_break = TRUE;     /* no need to continue loop */

        /* Device disconnection during port reset accidentally results in     */
        /* freezing the Synopsys core. In order to avoid that, a core reset is*/
        /* necessary. */
        synopsys_reset( unit );

        /* Wait for stable state. */
        oal_task_sleep( 10 );
      }
    }
    else
    {
      if ( ( synopsys_uh_connected( unit ) == 0 )
          || ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PCDET ) ) != 0 ) ) /* check if device is disconnected or a connect-disconnect appeared */
      {
        hprt_save[unit] = 0;
        (void)oal_event_set( &usbh_pmgr_event
                            , USBH_PMGR_EVENT_FLAG
                            , usbh_pmgr_task_id );

        rc = USBH_ERR_REMOVED; /* as the device was diconnected during reset, we return error. */
        b_do_break = TRUE;     /* no need to continue loop */

        /* Device disconnection during port reset accidentally results in     */
        /* freezing the Synopsys core. In order to avoid that, a core reset is*/
        /* necessary. */
        synopsys_reset( unit );

        /* Wait for stable state. */
        oal_task_sleep( 10 );
      }
    }

    if ( b_do_break == TRUE )
    {
      break;
    }

    ++retry;
    oal_task_sleep( 10 );
  }
  while ( ( retry < SYNOPSYS_RESET_RETRY )
         && ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PCDET ) ) == 0 )
         && ( synopsys_uh_connected( unit ) != 0 ) );

  if ( retry < SYNOPSYS_RESET_RETRY )
  {
    if ( cstate[unit] == CSTATE_RESTART )
    {
      if ( ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PCDET ) ) != 0 )
          || ( synopsys_uh_connected( unit ) == 0 ) )
      {
        cstate[unit] = CSTATE_DISCONN;
      }
      else
      {
        /* The core has been restarted. From now on, port scans will return  */
        /* USBH_STATE_CONNECTED (unless device gets disconnected). */
        cstate[unit] = CSTATE_RESTART_END;
      }

      (void)oal_event_set( &usbh_pmgr_event
                          , USBH_PMGR_EVENT_FLAG
                          , usbh_pmgr_task_id );
    }
  }
  else
  {
    rc = USBH_ERR_REMOVED;
  }

#if OAL_INTERRUPT_ENABLE
  synopsys_uh_hub_it_enable( unit );
  HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif

  return rc;
} /* synopsys_uh_hub_port_reset */


/*
** Disable port
*/
int synopsys_uh_hub_port_disable ( t_usbh_unit_id unit, uint8_t port )
{
  (void)unit;
  (void)port;
  HCC_C( HCC_OTG_HPRT( BASE ), PENA );
  return USBH_SUCCESS;
}


/*
** Suspend port
*/
int synopsys_uh_hub_suspend ( t_usbh_unit_id unit, uint8_t port )
{
  uint32_t  temp_reg;

  temp_reg = HCC_OTG_HPRT( BASE );      /* read the register first */
  HCC_C( temp_reg, PENA );              /* avoid changing Port Enabled State */
  HCC_S( temp_reg, PSUSP );             /* set Suspended state */

  HCC_OTG_HPRT( BASE ) = temp_reg;      /* write back the register */

  cstate[unit] = CSTATE_SUSP;

  return USBH_SUCCESS;
}


/*
** Resume port
*/
int synopsys_uh_hub_resume ( t_usbh_unit_id unit, uint8_t port )
{
  uint32_t  temp_reg;

  temp_reg = HCC_OTG_HPRT( BASE );

  HCC_C( temp_reg, PENA );              /* avoid changing Port Enabled State */
  HCC_C( temp_reg, PSUSP );             /* clear Suspended state */
  HCC_S( temp_reg, PRES );              /* set Resume state */

  HCC_OTG_HPRT( BASE ) = temp_reg;      /* write the register */
  oal_task_sleep( 20 );                 /* delay 20 ms */
  HCC_C( temp_reg, PSUSP );             /* clear Suspended state */
  HCC_C( temp_reg, PRES );              /* clear Resume state */

  HCC_OTG_HPRT( BASE ) = temp_reg;      /* write back the register */

  cstate[unit] = CSTATE_CONN;

  return USBH_SUCCESS;
} /* synopsys_uh_hub_resume */


/*
** Check device connect,disconnect,overcurrent.
*/
int synopsys_uh_hub_scan ( t_usbh_unit_id unit, t_hub_scan_inf * hsi, uint8_t * hsi_cnt )
{
  int       rc = USBH_SUCCESS;
  uint32_t  hprt_loc;

#if OAL_INTERRUPT_ENABLE
  uint32_t  hprt_temp;
#endif

#if OAL_INTERRUPT_ENABLE
  hprt_temp = HCC_OTG_GINTMSK_HOST( BASE );

  if ( HCC_R( hprt_temp, HPRTINT ) != 0u )
  {
    synopsys_uh_hub_it_disable( unit );   /* disable HPRTINT interrupt to avoid change
                                                        of hprt_save during reading it */
  }

#endif
  hprt_loc = hprt_save[unit];
#if OAL_INTERRUPT_ENABLE
  if ( HCC_R( hprt_temp, HPRTINT ) != 0u )
  {
    synopsys_uh_hub_it_enable( unit );   /* re-enable HPRTINT interrupt */
  }

#endif

  *hsi_cnt = 0;

  /* Accidentally (very rarely) the port may become disabled without any     */
  /* known reason. If this is the case, PENA is cleared while cstate shows   */
  /* that the port is still connected. The third condition below is to report*/
  /* a port change in this case. This will result in a port reset, thus,     */
  /* enabling the port again.  */
  if ( ( hprt_loc & ( HCC_M( PCDET ) | HCC_M( POCCHNG ) ) )
      || ( HCC_R( hprt_loc, PCSTS ) != cstate[unit] )
      || ( ( cstate[unit] == CSTATE_CONN ) && ( ( ( hprt_loc & HCC_M( PENA ) ) == 0u ) ) ) )
  {
    hsi->state = 0;
    hsi->port = 0;

    if ( hprt_loc & HCC_M( POCCHNG ) )
    {
      hsi->state = USBH_STATE_OVERCURRENT;
    }
    else
    {
      if ( hprt_loc & HCC_M( PCSTS ) )
      {
        if ( cstate[unit] == CSTATE_RESTART )
        {
          hsi->state = USBH_STATE_DISCONNECTED;
        }
        else
        {
#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
          if ( cstate[unit] != CSTATE_FORCE_DISCONN )
#endif
          {
            hsi->state = USBH_STATE_CONNECTED;

            if ( cstate[unit] == CSTATE_SUSP )
            {
              synopsys_uh_hub_resume( unit, 0 ); /* initiate resume */
            }

            if ( cstate[unit] != CSTATE_RESTART_END )
            {
              cstate[unit] = CSTATE_CONN;
            }
          }
        }
      }
      else
      {
        hsi->state = USBH_STATE_DISCONNECTED;
        cstate[unit] = CSTATE_DISCONN;
      }
    }

    if ( cstate[unit] == CSTATE_RESTART_END )
    {
      cstate[unit] = CSTATE_CONN;
    }
    else
    {
#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
      if ( cstate[unit] == CSTATE_FORCE_DISCONN )
      {
        synopsys_reset( unit );

        if ( ( HCC_OTG_HPRT( BASE ) & HCC_M( PCSTS ) ) != 0u )
        {
          cstate[unit] = CSTATE_CONN;
          hsi->state = USBH_STATE_CONNECTED;
        }
        else
        {
          cstate[unit] = CSTATE_DISCONN;
          hsi->state = USBH_STATE_DISCONNECTED;
        }
      }

#endif /* if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) ) */
      ( *hsi_cnt )++;
    }
  }

  if ( *hsi_cnt == 0 )
  {
    rc = USBH_ERR_NOT_AVAILABLE;
  }

  return rc;
} /* synopsys_uh_hub_scan */


/*
** Initialize root HUB
*/
int synopsys_uh_hub_init ( t_usbh_unit_id unit )
{
  psp_memset( hprt_save, 0, sizeof( hprt_save ) );
  psp_memset( cstate, 0, sizeof( cstate ) );
  HCC_C( HCC_OTG_HPRT( BASE ), PPWR );         /* disable power */
  return USBH_SUCCESS;
}


/*
** Start root HUB
*/
int synopsys_uh_hub_start ( t_usbh_unit_id unit )
{
  HCC_S( HCC_OTG_HPRT( BASE ), PPWR );         /* enable power */

  return USBH_SUCCESS;
}


/*
** Stop root HUB
*/
int synopsys_uh_hub_stop ( t_usbh_unit_id unit )
{
  HCC_C( HCC_OTG_HPRT( BASE ), PPWR );         /* disable power */
#if OAL_INTERRUPT_ENABLE
  synopsys_uh_hub_it_disable( unit );   /* disable interrupt */
#endif
  return USBH_SUCCESS;
}


/*
** Checks if device is connected
*/
int synopsys_uh_connected ( t_usbh_unit_id unit )
{
  return HCC_R( HCC_OTG_HPRT( BASE ), PCSTS );
}

