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
#ifndef _FAT_H_
#define _FAT_H_

#include "../../version/ver_fat.h"
#if VER_FAT_MAJOR != 8
 #error "VER_FAT_MAJOR invalid"
#endif
#if VER_FAT_MINOR != 17
 #error "VER_FAT_MINOR invalid"
#endif


#include "../../api/api_fs_err.h"     /* we use common error codes in FAT, SAFE and CAPI */
#include "../../api/api_fat.h"
#include "../../config/config_fat.h"

#if FN_CAPI_USED
 #include "../../config/config_capi.h"
#endif

#include "../../api/api_fat.h"
#include "fat_m.h"

#if SAFEFAT
 #include "../safe/safefat.h"
#endif

#include "../../oal/oal_task.h"
#include "../../version/ver_oal.h"

#if VER_OAL_MAJOR != 2
 #error "VER_OAL_MAJOR invalid"
#endif


#ifdef __cplusplus
extern "C" {
#endif

#define F_DEF_PART_ALIGN 16             /* default partition alignment */

/* BOOT record */
typedef struct
{
  unsigned char   jump_code[3];
  unsigned char   OEM_name[8];
  unsigned short  bytes_per_sector;
  unsigned char   sector_per_cluster;
  unsigned short  reserved_sectors;
  unsigned char   number_of_FATs;
  unsigned short  max_root_entry;
  unsigned short  number_of_sectors_less32;  /*  <32M  */
  unsigned char   media_descriptor;
  unsigned short  sector_per_FAT;
  unsigned short  sector_per_Track;
  unsigned short  number_of_heads;
  unsigned long   number_of_hidden_sectors;
  unsigned long   number_of_sectors;

  /* only on fat32 */
  unsigned long   sector_per_FAT32;
  unsigned short  extflags;
  unsigned short  fsversion;
  unsigned long   rootcluster;
  unsigned short  fsinfo;
  unsigned short  bkbootsec;
  unsigned char   reserved[12];

  /* fat12-fat16-fat32 */
  unsigned short  logical_drive_num;
  unsigned char   extended_signature;
  unsigned long   serial_number;
  unsigned char   volume_name[11];
  unsigned char   FAT_name[8];
  unsigned char   executable_marker[2];
} F_BOOTRECORD;


#if LFN_ENABLE

typedef struct
{
  W_CHAR         name[261];   /* with zero term */
  unsigned char  ord;
  unsigned char  chksum;
  unsigned char  state;
  unsigned long  start;
  unsigned long  end;
} F_LFNINT;

enum
{
/* 0 */
  F_LFNSTATE_LFN            /* lfn is useable */
  , /* 1 */ F_LFNSTATE_SFN  /* lfn is useable, contains short filename */
  , /* 2 */ F_LFNSTATE_NEXT /* lfn need more entry */
  , /* 3 */ F_LFNSTATE_INV  /* invalid lfn */
};

#endif  /* LFN_ENABLE */

typedef struct
{
  char           name[F_MAXSNAME];   /* 8+3 filename */
  char           ext[F_MAXSEXT];     /* 8+3 extension */
  unsigned char  attr;               /* 00ADVSHR */

  unsigned char  ntres;
  unsigned char  crttimetenth;
  unsigned char  crttime[2];
  unsigned char  crtdate[2];
  unsigned char  lastaccessdate[2];

  unsigned char  clusterhi[2];   /* FAT32 only */
  unsigned char  ctime[2];
  unsigned char  cdate[2];
  unsigned char  clusterlo[2];   /* fat12,fat16,fat32 */
  unsigned char  filesize[4];
} F_DIRENTRY;

/* 1st char in 8+3 if entry is deleted*/
#define F_DELETED_CHAR ( (char)0xe5 )


/* 0xe5 will be stored as 0x05 to preserve the meaning of F_DELETED_CHAR */
#if F_SHIFT_JIS_SUPPORT
 #define F_ALT_DELETED_CHAR ( (char)0x05 )
#endif


/* lower case name */
#define NTRES_SL_NAME 0x08
#define NTRES_SL_EXT  0x10

/* define for long filename entry in directory entry*/
#define F_ATTR_LFN    ( F_ATTR_VOLUME | F_ATTR_SYSTEM | F_ATTR_HIDDEN | F_ATTR_READONLY )

#if LFN_ENABLE

typedef struct
{
  unsigned char  ord;

  unsigned char  lfn_1;
  unsigned char  lfnhi_1;

  unsigned char  lfn_2;
  unsigned char  lfnhi_2;

  unsigned char  lfn_3;
  unsigned char  lfnhi_3;

  unsigned char  lfn_4;
  unsigned char  lfnhi_4;

  unsigned char  lfn_5;
  unsigned char  lfnhi_5;

  unsigned char  attr;  /* 00ADVSHR */
  unsigned char  type;  /* always 0 */

  unsigned char  chksum;

  unsigned char  lfn_6;
  unsigned char  lfnhi_6;

  unsigned char  lfn_7;
  unsigned char  lfnhi_7;

  unsigned char  lfn_8;
  unsigned char  lfnhi_8;

  unsigned char  lfn_9;
  unsigned char  lfnhi_9;

  unsigned char  lfn_10;
  unsigned char  lfnhi_10;

  unsigned char  lfn_11;
  unsigned char  lfnhi_11;

  unsigned char  clusterlo[2];   /* fat12,fat16,fat32 */

  unsigned char  lfn_12;
  unsigned char  lfnhi_12;

  unsigned char  lfn_13;
  unsigned char  lfnhi_13;
} F_LFN;

#endif /* LFN_ENABLE  */

/* definitions for FAT entry */
#define F_CLUSTER_FREE     ( (unsigned long)0x00000000 )
#define F_CLUSTER_RESERVED ( (unsigned long)0x0ffffff0 )
#define F_CLUSTER_BAD      ( (unsigned long)0x0ffffff7 )
#define F_CLUSTER_LAST     ( (unsigned long)0x0fffffff )
#define F_CLUSTER_LAST_MIN ( (unsigned long)0x0ffffff8 )
#define F_CLUSTER_LAST_MAX ( (unsigned long)0x0fffffff )

typedef struct
{
  unsigned long  sector;   /* start sector */
  unsigned long  num;      /* number of sectors */
} F_SECTOR;


#if USE_MALLOC

 #define F_MAXFILES_SHIFT  11
 #define N_MALLOC_MAXFILES ( ( 1 << F_MAXFILES_SHIFT ) - 1 )
 #define N_FILES_INIT      8                    /* initial length of p_filesystem->p_file_table array */

#else

 #if F_MAXFILES > 0xffff  /* maximum number of files */
  #error F_MAXFILES should be less than 65535
 #elif F_MAXFILES > 0x7fff
  #define F_MAXFILES_SHIFT 16
 #elif F_MAXFILES > 0x3fff
  #define F_MAXFILES_SHIFT 15
 #elif F_MAXFILES > 0x1fff
  #define F_MAXFILES_SHIFT 14
 #elif F_MAXFILES > 0x0fff
  #define F_MAXFILES_SHIFT 13
 #elif F_MAXFILES > 0x07ff
  #define F_MAXFILES_SHIFT 12
 #elif F_MAXFILES > 0x03ff
  #define F_MAXFILES_SHIFT 11
 #elif F_MAXFILES > 0x01ff
  #define F_MAXFILES_SHIFT 10
 #elif F_MAXFILES > 0x00ff
  #define F_MAXFILES_SHIFT 9
 #elif F_MAXFILES > 0x007f
  #define F_MAXFILES_SHIFT 8
 #elif F_MAXFILES > 0x003f
  #define F_MAXFILES_SHIFT 7
 #elif F_MAXFILES > 0x001f
  #define F_MAXFILES_SHIFT 6
 #elif F_MAXFILES > 0x000f
  #define F_MAXFILES_SHIFT 5
 #else /* if F_MAXFILES > 0xffff */
  #define F_MAXFILES_SHIFT 4
 #endif /* if F_MAXFILES > 0xffff */

#endif /* elif USE_MALLOC */


/*  definitions for FN_FILE internally used  */

typedef struct
{
  int     N;
  char  * ptr;
#if USE_MALLOC
  F_POS * pos;
#else
  F_POS * pos;
  F_POS   posbuf[WR_DATACACHE_SIZE];
#endif
} t_WrDataCache;

typedef struct FN_FILEINT  FN_FILEINT;

typedef struct FN_FILEINT
{
  FN_FILE         file;
  long            modified;
  int             drivenum; /*  0-A 1-B 2-C  */
  unsigned long   abspos;
  unsigned long   relpos;
  unsigned long   filesize;
#if USE_MALLOC
  unsigned char * data;
  uint32_t        sz_data;
#else
  unsigned char   data[F_MAX_SECTOR_SIZE];
#endif
  int             datawritten;
  t_WrDataCache   WrDataCache;
  unsigned long   startcluster;
  F_POS           pos;
  F_POS           dirpos;
  long            state;
#if ( F_MAXSEEKPOS && NONSAFEFAT )
  long            seekpos[F_MAXSEEKPOS];
  long            seekprev[F_MAXSEEKPOS];
  long            seekshift;
#endif

  FN_FILEINT * syncafile;
  char         mode;
  char         dummy[3];

#if F_FILE_CHANGED_EVENT
  W_CHAR  filename[F_MAXPATHNAME + 2];
#endif

#if SAFEFAT
  S_FILE  s_cfo;
  S_FILE  s_cfn;
  char    s_name[8];
#endif
} _FN_FILEINT;

/* this bit signal if synchronization is required in append and read in state */
#define F_FILE_ST_SYNC         0x0001
#define F_FILE_ST_EOF          0x0002
#define F_FILE_ST_CRTTIME      0x0004
#if SAFEFAT
 #define F_FILE_ST_SAFESEEK    0x0008
#endif
#define F_FILE_ST_OPENEDSAFETY 0x0010


typedef struct
{
  unsigned long  clfree;
  unsigned long  clused;
  unsigned long  clbad;
} F_CLSPACE;

#if FATCACHE_ENABLE
 #define FATCACHE_SIZE ( vi->sz_fatcache )

typedef struct
{
  unsigned long  sector;
  unsigned char  modified;
} t_CacheDsc;

 #define T_CACHE_DSC_SIZE 8 /* size of the t_CacheDsc structure - must be changed if t_CacheDsc changes */

typedef struct
{
  unsigned int    N;        /* number of sectors in the cache */
  unsigned int    Npos;     /* position in the cache */
  t_CacheDsc    * dsc;      /* points to an array of FATCACHE_SIZE * ( F_MAX_SECTOR_SIZE / F_DEF_SECTOR_SIZE ) elements
                             * FATCACHE_SIZE may vary by volumes - see fat_common.c */
  unsigned char * data;     /* points to an array of FATCACHE_SIZE * F_SZ_MAX_SECTORx bytes */
} t_FatCache;
#endif /* if FATCACHE_ENABLE */

typedef struct _F_VOLUME  _F_VOLUME;

typedef struct _F_VOLUME
{
  long          state;

  F_BOOTRECORD  bootrecord;

  F_SECTOR      firstfat;

  F_SECTOR      root;
  F_SECTOR      data;

#if FATCACHE_ENABLE
  t_FatCache      fatcache;
  unsigned char * fat;
  uint16_t        sz_fatcache;          /* size of FATCACHE in sectors */
  uint16_t        n_fatcache_blocks;    /* number of FATCACHE blocks */
  uint16_t        n_fatcache_readahead; /* number of sectors in a FATCACHE block */
#else
  unsigned char * fat;                  /* points to a buffer of F_SZ_MAX_SECTORx bytes */
#endif
  unsigned long   fatsector;
  long            fatmodified;

#if F_DIRCACHE
  uint16_t        n_dircache_sectors;   /* number of sectors in DIRCACHE */
  unsigned char * dircache;             /* points to an array of F_N_DIRCACHE_SECTORSx * F_SZ_MAX_SECTORx bytes */
  unsigned long   dircache_start;
  unsigned long   dircache_size;
#endif
  unsigned char * direntry;             /* points to an array of F_SZ_MAX_SECTORx bytes */
  unsigned long   direntrysector;

  unsigned long   lastalloccluster;

#if USE_TASK_SEPARATED_CWD
  W_CHAR * cwd;                      /* current working folders in this volume points to task cwd */
#else
  W_CHAR   cwd[FN_MAXPATHNAME];      /* current working folders in this volume */
#endif

#if F_VOLNAME_SUPPORT
  W_CHAR  a_volname[FN_MAXPATHNAME];            /* name of the volume */
#endif

  long            mediatype;
  F_CLSPACE       clspace;           /* calculated disk space */
  char            cspaceok;
#if FATBITFIELD_ENABLE && USE_MALLOC
  unsigned char * fatbitfield;
#endif
  int             partition;
  unsigned long   sectorstart;
  unsigned long   sectornum;
  F_PHY           phy;

  F_MUTEX_TYPE    mutex;
#if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 )
  F_TASKID_TYPE   task_id;
  uint32_t        task_id_valid;
#endif
  F_DRIVER      * driver;

  unsigned char * sectorbuffer;         /* points to an array of F_SZ_MAX_SECTORx bytes */

#if SAFEFAT
  F_SAFE  safe;
#endif

#if LFN_ENABLE
  unsigned char  pbitp[64];
#endif

#if F_MAXSEEKPOS
  uint16_t  seekpos_enabled;
#endif

  uint32_t  sz_max_sector;          /* maximum sector size supported by the volume */

#if USE_MALLOC
  uint32_t    drivenum;             /*  0-A 1-B 2-C  */
  _F_VOLUME * p_next;               /* next volume descriptor in chain */
  uint8_t   * p_volume_buffer;      /* common buffer for all F_VOLUME members */
#endif
} F_VOLUME;

#define F_FAT12_MAX_CLUSTER 0xFF0
#define F_FAT16_MAX_CLUSTER 0xFFF0

#define F_RES_FILES         1


#if !USE_MALLOC || FN_CAPI_USED

typedef struct
{
  F_VOLUME      volumes[FN_MAXVOLUME];      /* volumes */
  FN_FILEINT    files[F_MAXFILES];
  FN_FILEINT    res_files[F_RES_FILES];     /* reserved file for internal use */
 #if ( FAT_MAXTASK != 1 ) || ( OAL_TASK_POLL_MODE == 0 )
  F_MUTEX_TYPE  g_resfile_mutex;
 #endif
  uintptr_t     drvbldnum;                  /* drive build number for file.reference */
 #if ( !USE_TASK_SEPARATED_CWD )
  int           f_curdrive;
 #endif
} FN_FILESYSTEM;

 #if ( !FN_CAPI_USED )
typedef struct
{
  uint32_t       used;              /* this entry is used */
  F_TASKID_TYPE  ID;                /* task id */

  #if USE_TASK_SEPARATED_CWD
  int  f_curdrive;                  /* current drive */
  struct
  {
    W_CHAR  cwd[FN_MAXPATHNAME];    /* current working folders in this volume */
  } f_vols[FN_MAXVOLUME];
  #endif

  F_MUTEX_TYPE * pmutex;
  int            lasterror;         /* last error in this task */
} F_MULTI;
 #endif /* if ( !FN_CAPI_USED ) */

#else /* !USE_MALLOC */

typedef struct
{
  FN_FILEINT * p_file;
} FN_FILE_TABLE;

typedef struct
{
  int             max_volumes;
  int             max_files;

  F_VOLUME      * p_volumes;            /* F_VOLUME structures in a linked list */
  F_MUTEX_TYPE    g_vol_mutex;          /* mutex for accessing and manipulating p_volumes */
  FN_FILE_TABLE * p_file_table;
  FN_FILEINT    * res_files;            /* reserved file for internal use */
  F_MUTEX_TYPE    g_resfile_mutex;
  uint32_t        sz_max_sector;        /* maximum sector size supported by *res_files */
  uintptr_t       drvbldnum;            /* drive build number for file.reference */
 #if ( !USE_TASK_SEPARATED_CWD )
  int             f_curdrive;
 #endif
  uint32_t        sz_partition_buffer;  /* size of *p_partition_buffer */
  uint8_t       * p_partition_buffer;   /* sector buffer for f_getpartition() and f_createpartition() */
} FN_FILESYSTEM;


 #if USE_TASK_SEPARATED_CWD
typedef struct _F_MULTI_VOLS_T  _F_MULTI_VOLS_T;

typedef struct _F_MULTI_VOLS_T
{
  uint32_t          drivenum;               /* volume number */
  W_CHAR            cwd[FN_MAXPATHNAME];    /* current working folder on this volume */
  _F_MULTI_VOLS_T * p_next;                 /* next volume */
} F_MULTI_VOLS;
 #endif

typedef struct _F_MULTI_T  _F_MULTI_T;

typedef struct _F_MULTI_T
{
  uint32_t       used;              /* this entry is used */
  _F_MULTI_T   * p_next;            /* next F_MULTI item in list */
  F_TASKID_TYPE  ID;                /* task id */

 #if USE_TASK_SEPARATED_CWD
  int            f_curdrive;        /* current drive */
  F_MULTI_VOLS * f_vols;            /* current working folders in this volume */
  /* fn_init( ... ) will allocate space for FN_MAXVOLUME elements in f_vols */
 #endif

  F_VOLUME * p_vi;                  /* volume holding the mutex or NULL */

  int        lasterror;             /* last error in this task */
} F_MULTI;

#endif /* else !USE_MALLOC */


/*  current file opening modes */

enum
{
/*  0 */
  FN_FILE_CLOSE,

/*  1 */ FN_FILE_RD,

/*  2 */ FN_FILE_WR,

/*  3 */ FN_FILE_A,

/*  4 */ FN_FILE_RDP,

/*  5 */ FN_FILE_WRP,

/*  6 */ FN_FILE_AP,

/*  7 */ FN_FILE_WRERR,

/*  8 */ FN_FILE_LOCKED
};

#define FN_FILE_ABORT_FLAG 0x40 /* signal for file is aborted */

/*  current drive modes */

enum
{
/*  0 */
  F_STATE_NONE,

/*  1 */ F_STATE_NEEDMOUNT,

/*  2 */ F_STATE_WORKING,

/*  3 */ F_STATE_WORKING_WP /* working but write protected */
};


/****************************************************************************
 *
 * exported functions
 *
 ***************************************************************************/

int fn_initvolume ( F_MULTI * fm, int drvnumber, F_DRIVERINIT driver_init, unsigned long driver_param );
int fn_initvolumepartition ( F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition );
int fn_delvolume ( F_MULTI * fm, int drvnumber );
int fn_get_volume_count ( F_MULTI * fm );
int fn_get_volume_list ( F_MULTI * fm, int * buf );
int fn_checkvolume ( F_MULTI * fm, int drvnumber );
#if F_VOLNAME_SUPPORT
int fn_setvolname ( F_MULTI * p_fm, int drivenum, const char * p_name );
int fn_getvolname ( F_MULTI * p_fm, int drivenum, char * p_buffer, int maxlen );
#endif
int fn_releasedriver ( F_MULTI * fm, F_DRIVER * driver );
int fn_format ( F_MULTI * fm, int drivenum, long fattype );
int fn_getcwd ( F_MULTI * fm, char * buffer, int maxlen );
int fn_getdcwd ( F_MULTI * fm, int drivenum, char * buffer, int maxlen );
int fn_chdrive ( F_MULTI * fm, int drivenum );
int fn_getdrive ( F_MULTI * fm );
int fn_getfreespace ( F_MULTI * fm, int drivenum, FN_SPACE * pspace );

int fn_chdir ( F_MULTI * fm, const char * dirname );
int fn_mkdir ( F_MULTI * fm, const char * dirname );
int fn_rmdir ( F_MULTI * fm, const char * dirname );

int fn_findfirst ( F_MULTI * fm, const char * filename, FN_FIND * find );
int fn_findnext ( F_MULTI * fm, FN_FIND * find );
int fn_move ( F_MULTI * fm, const char * filename, const char * newname );
int fn_rename ( F_MULTI * fm, const char * oldname, const char * newname );
long fn_filelength ( F_MULTI * fm, const char * filename );

#if SAFEFAT
int fn_abortclose ( F_MULTI * fm, FN_FILE * filehandle );
#endif
int fn_close ( F_MULTI * fm, FN_FILE * filehandle );
int fn_flush_filebuffer ( F_MULTI * fm, FN_FILE * file );
int fn_flush ( F_MULTI * fm, FN_FILE * file );
FN_FILE * fn_open ( F_MULTI * fm, const char * filename, const char * mode );
#if ( SAFEFAT && NONSAFEFAT )
FN_FILE * fn_open_nonsafe ( F_MULTI * fm, const char * filename, const char * mode );
#endif
FN_FILE * fn_open_pos ( F_MULTI * fm, const char * filename, const char * mode, const F_POS * p_pos );
FN_FILE * fn_truncate ( F_MULTI * fm, const char * filename, unsigned long length );
int fn_ftruncate ( F_MULTI * fm, FN_FILE * filehandle, unsigned long length );

long fn_read ( F_MULTI * fm, void * buf, long size, long size_st, FN_FILE * filehandle );
long fn_write ( F_MULTI * fm, const void * buf, long size, long size_st, FN_FILE * filehandle );

int fn_seek ( F_MULTI * fm, FN_FILE * filehandle, long offset, long whence );
int fn_seteof ( F_MULTI * fm, FN_FILE * filehandle );

long fn_tell ( F_MULTI * fm, FN_FILE * filehandle );
int fn_getc ( F_MULTI * fm, FN_FILE * filehandle );
int fn_putc ( F_MULTI * fm, int ch, FN_FILE * filehandle );
int fn_rewind ( F_MULTI * fm, FN_FILE * filehandle );
int fn_eof ( F_MULTI *, FN_FILE * filehandle );

int fn_gettimedate ( F_MULTI * fm, const char * filename, unsigned short * pctime, unsigned short * pcdate );
int fn_settimedate ( F_MULTI * fm, const char * filename, unsigned short ctime, unsigned short cdate );
int fn_delete ( F_MULTI * fm, const char * filename, unsigned char delcontent );
int fn_stat ( F_MULTI * fm, const char * filename, F_STAT * stat );

int fn_getattr ( F_MULTI * fm, const char * filename, unsigned char * attr );
int fn_setattr ( F_MULTI * fm, const char * filename, unsigned char attr );

int fn_getlabel ( F_MULTI * fm, int drivenum, char * label, long len );
int fn_setlabel ( F_MULTI * fm, int drivenum, const char * label );

int fn_get_oem ( F_MULTI * fm, int drivenum, char * str, long maxlen );

#if HCC_UNICODE
 #if F_VOLNAME_SUPPORT
int fn_wsetvolname ( F_MULTI * p_fm, int drivenum, const wchar * p_name );
int fn_wgetvolname ( F_MULTI * p_fm, int drivenum, wchar * p_buffer, int maxlen );
 #endif
int fn_wgetcwd ( F_MULTI * fm, wchar * buffer, int maxlen );
int fn_wgetdcwd ( F_MULTI * fm, int drivenum, wchar * buffer, int maxlen );
int fn_wchdir ( F_MULTI * fm, const wchar * dirname );
int fn_wmkdir ( F_MULTI * fm, const wchar * dirname );
int fn_wrmdir ( F_MULTI * fm, const wchar * dirname );
int fn_wfindfirst ( F_MULTI * fm, const wchar * filename, FN_WFIND * find );
int fn_wfindnext ( F_MULTI * fm, FN_WFIND * find );
int fn_wmove ( F_MULTI * fm, const wchar * filename, const wchar * newname );
int fn_wrename ( F_MULTI * fm, const wchar * oldname, const wchar * newname );
long fn_wfilelength ( F_MULTI * fm, const wchar * filename );
FN_FILE * fn_wopen ( F_MULTI * fm, const wchar * filename, const wchar * mode );
 #if ( SAFEFAT && NONSAFEFAT )
FN_FILE * fn_wopen_nonsafe ( F_MULTI * fm, const wchar * filename, const wchar * mode );
 #endif
FN_FILE * fn_wtruncate ( F_MULTI * fm, const wchar * filename, unsigned long length );
int fn_wstat ( F_MULTI * fm, const wchar * filename, F_STAT * stat );
int fn_wgettimedate ( F_MULTI * fm, const wchar * filename, unsigned short * pctime, unsigned short * pcdate );
int fn_wsettimedate ( F_MULTI * fm, const wchar * filename, unsigned short ctime, unsigned short cdate );
int fn_wdelete ( F_MULTI * fm, const wchar * filename, unsigned char delcontent );
int fn_wgetattr ( F_MULTI * fm, const wchar * filename, unsigned char * attr );
int fn_wsetattr ( F_MULTI * fm, const wchar * filename, unsigned char attr );
#endif /* if HCC_UNICODE */

#define _f_toupper( ch ) ( ( ( ch ) >= 'a' && ( ch ) <= 'z' ) ? ( ( ch ) - 'a' + 'A' ) : ( ch ) )

#if HCC_UNICODE
wchar * _towchar ( wchar * nconv, const char * s );
#endif
int _f_getdirsector ( F_VOLUME * vi, unsigned long sector );

#if SAFEFAT
int safe_docommands ( F_VOLUME * vi );
int safe_ready ( F_VOLUME * vi );
int safe_reset ( F_VOLUME * vi );
int safe_loadcommands ( F_VOLUME * vi );
int safe_poweron ( F_VOLUME * vi );
int safe_cfremove ( F_VOLUME * vi, char * name );
int safe_copycfn ( F_VOLUME * vi, char * name );
int safe_writede ( F_VOLUME * vi, unsigned long sector, unsigned short pos, F_DIRENTRY * de );
int safe_setcluster ( F_VOLUME * vi, unsigned long cluster, unsigned long value );
int safe_deletechain ( F_VOLUME * vi, unsigned long startcluster, char lastchain, unsigned char delcontent );
int safe_cfclose ( F_VOLUME * vi, FN_FILEINT * f );
int safe_cfflush ( F_VOLUME * vi, FN_FILEINT * f );
int safe_seteof ( F_VOLUME * vi, FN_FILEINT * f, char removeall );
int safe_entercommand ( F_VOLUME * vi );
int safe_fix_filelengths ( F_VOLUME * vi );
int cf_opensyncafile ( F_VOLUME * vi, FN_FILEINT * f );
int cf_reloadcfo ( F_VOLUME * vi, FN_FILEINT * f );
int cf_create ( F_VOLUME * vi, FN_FILEINT * f, char copyboth, unsigned long lastcfncluster );
int cf_remove ( F_VOLUME * vi, char * name );
int cf_copycfn ( F_VOLUME * vi, char * name );
int cf_getcluster ( F_VOLUME * vi, FN_FILEINT * f, uint32_t * pclo, uint32_t * pcln );
int cf_setnextcluster ( F_VOLUME * vi, FN_FILEINT * f );
int cf_setclusternew ( F_VOLUME * vi, FN_FILEINT * f, unsigned long cln );
int cf_seektozero ( F_VOLUME * vi, FN_FILEINT * f );
int cf_copyclustercontent ( F_VOLUME * vi, unsigned long destcluster, unsigned long soucluster );
int cf_getpositions ( F_VOLUME * vi, FN_FILEINT * f, unsigned long * popos, unsigned long * pnpos );
int cf_setpositions ( F_VOLUME * vi, FN_FILEINT * f, unsigned long opos, unsigned long npos );
int _s_restoreclusters ( F_VOLUME * vi, char * name );
int cf_flush ( F_VOLUME * vi, FN_FILEINT * f );
#endif /* if SAFEFAT */

#ifdef __cplusplus
}
#endif

#include "fat_m.h"


/****************************************************************************
 *
 * end of fat.h
 *
 ***************************************************************************/

#endif /* _FAT_H_ */


