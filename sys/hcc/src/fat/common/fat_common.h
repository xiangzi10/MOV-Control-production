/***************************************************************************
 *
 *            Copyright (c) 2003-2016 by HCC Embedded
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
#ifndef _FAT_COMMON_H_
#define _FAT_COMMON_H_

#include "../../config/config_fat.h"
#include "../../api/api_fat.h"
#include "fat.h"

#include "../../version/ver_fat.h"
#if VER_FAT_MAJOR != 8
 #error "VER_FAT_MAJOR invalid"
#endif
#if VER_FAT_MINOR != 17
 #error "VER_FAT_MINOR invalid"
#endif

#include "../../oal/oal_task.h"
#include "../../version/ver_oal.h"

#if VER_OAL_MAJOR != 2
 #error "VER_OAL_MAJOR invalid"
#endif


#ifdef __cplusplus
extern "C" {
#endif

/* defines for combining SAFE and NON-SAFE version */
#if ( !SAFEFAT ) && ( !NONSAFEFAT )
 #error "SAFEFAT or NONSAFEFAT or both must be set to enable"
#endif

#if ( SAFEFAT && NONSAFEFAT )
 #define SAFEVOLUME    if ( vi->safe.state & S_SAFE_VOLUME )
 #define NONSAFEVOLUME if ( !( vi->safe.state & S_SAFE_VOLUME ) )
 #define SAFEFILE( file )    if ( file->state & F_FILE_ST_OPENEDSAFETY )
 #define NONSAFEFILE( file ) if ( !( file->state & F_FILE_ST_OPENEDSAFETY ) )
#else
 #define SAFEVOLUME
 #define NONSAFEVOLUME
 #define SAFEFILE( file )
 #define NONSAFEFILE( file )
#endif


/* retry counter for read and write */
#define RDWR_RETRY         3

/* minimum supported sector size */
#define F_MIN_SECTOR_SHIFT 9
#define F_MIN_SECTOR_SIZE  ( 1 << F_MIN_SECTOR_SHIFT )


/* global variables */
extern FN_FILESYSTEM * p_filesystem;
#if USE_MALLOC || ( FN_MAXTASK != 1 ) || ( OAL_TASK_POLL_MODE == 0 )
extern F_MUTEX_TYPE    g_fatmutex;
#endif

#if !USE_MALLOC

 #if ( !FN_CAPI_USED )
extern F_MULTI  g_multi[FN_MAXTASK];
 #endif

#else /* if !USE_MALLOC */

extern F_MULTI * g_multi;

 #define FN_MAXVOLUME p_filesystem->max_volumes
 #define F_MAXFILES   p_filesystem->max_files
#endif /* elif !USE_MALLOC */


/* global functions */
int fn_setlasterror ( F_MULTI * fm, int errorcode );
void fn_setlasterror_noret ( F_MULTI * fm, int errorcode );
int fn_createdriver ( F_MULTI * fm, F_DRIVER * * driver, F_DRIVERINIT driver_init, unsigned long driver_param );
int32_t fn_createpartition_align ( F_MULTI * fm, F_DRIVER * p_drv, int32_t n_pars, const F_PARTITION * p_pars, int32_t sec_align );
#if ( SAFEFAT && NONSAFEFAT )
int fn_initvolume_nonsafe ( F_MULTI * fm, int drvnumber, F_DRIVERINIT driver_init, unsigned long driver_param );
int fn_initvolumepartition_nonsafe ( F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition );
#endif
int fn_getpartition ( F_DRIVER * driver, int parnum, F_PARTITION * par );
int fn_fstat ( F_MULTI * p_fm, FN_FILE * p_filehandle, F_STAT * p_stat );

int _f_readsector ( F_VOLUME * vi, void * data, unsigned long sector, int cnt );
int _f_writesector ( F_VOLUME * vi, void * data, unsigned long sector, int cnt );
int _f_getclustervalue ( F_VOLUME * vi, unsigned long cluster, unsigned long * pvalue );
void _f_clustertopos ( const F_VOLUME * vi, unsigned long cluster, F_POS * pos );
unsigned long _f_getdecluster ( const F_VOLUME * vi, F_DIRENTRY * de );
int _f_checkstatus ( F_VOLUME * vi, long * pstatus );
uint32_t _f_get_pvol ( F_MULTI * p_fm, int drivenum, F_VOLUME * * pp_vi, uint32_t take_mutex );
int _f_getvolume ( F_MULTI * fm, int drivenum, F_VOLUME * * pvi );
unsigned short _f_get16bitl ( void * ptr );
unsigned long _f_get32bitl ( void * ptr );
void _f_set16bitl ( void * ptr, unsigned short num );
void _f_set32bitl ( void * ptr, unsigned long num );
int _f_checklocked ( long drvnum, const F_POS * pos );
int _f_checkreadlocked ( F_VOLUME * vi, long drvnum, F_POS * pos, FN_FILEINT * * fapp );
int _f_check_apwr_locked ( long drvnum, const F_POS * pos, FN_FILEINT * ofile );
void _f_initentry ( F_DIRENTRY * de, const char * name, const char * ext );
int _f_alloccluster ( F_VOLUME * vi, unsigned long * pcluster );
int _f_dobadblock ( F_VOLUME * vi, FN_FILEINT * f );
int _f_setclustervalue ( F_VOLUME * vi, unsigned long cluster, unsigned long data );
int _f_writefatsector ( F_VOLUME * vi );
void _f_setdecluster ( const F_VOLUME * vi, F_DIRENTRY * de, unsigned long cluster );
int _f_fseek ( F_VOLUME * vi, F_MULTI * fm, FN_FILEINT * f, uint32_t offset, uint8_t forceread, uint8_t nowrite );
int _f_getcurrsector ( F_VOLUME * vi, FN_FILEINT * f, char * ptr, unsigned int * cnt );
int _f_removechain ( F_VOLUME * vi, unsigned long cluster );
int _f_removechainandcontent ( F_VOLUME * vi, unsigned long cluster );
FN_FILEINT * _f_check_handle ( FN_FILE * filehandle );
int _f_writedirsector ( F_VOLUME * vi );
unsigned long _f_getmaxcluster ( const F_VOLUME * vi );
int _f_writezeros ( F_VOLUME * vi, F_MULTI * fm, FN_FILEINT * f, unsigned long num );
void _f_setsyncafile ( F_VOLUME * vi, FN_FILEINT * afile );
void _f_syncfiles ( F_VOLUME * vi, F_MULTI * fm, const FN_FILEINT * file );
int _f_findopensize ( unsigned long * ofsize, int drivenum, F_POS * pos );
int _f_ioctl_endofdelete ( F_VOLUME * vi );
int _f_ioctl_multiplesectorerase ( F_VOLUME * vi, unsigned long sector, unsigned long sectorcou, void * buffer );

#if ( F_MAXSEEKPOS && NONSAFEFAT )
void _fn_removeseekpos ( FN_FILEINT * f, F_VOLUME * vi );
void _fn_initseekdivisor ( FN_FILEINT * f, F_VOLUME * vi );
#endif

#if FATCACHE_ENABLE
int _f_fatcache_flush ( F_VOLUME * vi );
#endif

int _f_mutex_get ( F_MULTI * fm, F_VOLUME * vi );
void _f_mutex_put ( F_MULTI * fm );


int fnGetTask ( F_MULTI * * fm );

#ifdef INTERNAL_MEMFN
void * _f_memset ( void *, int, unsigned long );
void * _f_memcpy ( void *, void *, unsigned long );
#endif

void _f_getcurrenttimedate ( uint16_t * pi_time, uint16_t * pi_date );

#ifdef __cplusplus
}
#endif


#endif /* _FAT_COMMON_H_ */

