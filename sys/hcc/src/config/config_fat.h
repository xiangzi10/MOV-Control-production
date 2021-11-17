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
#ifndef _CONFIG_FAT_H_
#define _CONFIG_FAT_H_

#include "../version/ver_fat.h"
#if VER_FAT_MAJOR != 8
 #error "VER_FAT_MAJOR invalid"
#endif
#if VER_FAT_MINOR != 17
 #error "VER_FAT_MINOR invalid"
#endif


/****************************************************************************
 *
 * enable this if CAPI (Common API) is used
 *
 ***************************************************************************/
#define FN_CAPI_USED 0


/****************************************************************************
 *
 * OEM name
 *
 ***************************************************************************/
#define OEM_NAME     "MSDOS5.0"

/*#define OEM_NAME "EFFSFAT"*/


/****************************************************************************
 *
 *  Set F_LONGFILENAME to 1 to enable long filenames.
 *  Set it to 0 to support 8+3 format filenames only.
 *
 ***************************************************************************/
#define F_LONGFILENAME 1


/* definitions for short filenames */
#define F_MAXSNAME     8            /*  8 byte name  */
#define F_MAXSEXT      3            /*  3 byte extension  */


/****************************************************************************
 *
 *  Constants when not using CAPI
 *
 ***************************************************************************/
#if !FN_CAPI_USED


/****************************************************************************
 *
 *  Set HCC_UNICODE to 1 to enable Unicode support
 *  Unicode support will enable long filenames as well.
 *
 ***************************************************************************/
 #define HCC_UNICODE 0


/****************************************************************************
 *
 *  Wide-character functions use arguments and variables of type 'wchar' which
 *  can be redefined here.
 *
 ***************************************************************************/
 #ifdef __cplusplus
extern "C" {
 #endif

 #if HCC_UNICODE
typedef unsigned short  wchar;
 #endif

 #ifdef __cplusplus
}
 #endif


/****************************************************************************
 *
 *  Set USE_MALLOC to 0 when building FAT from sources and linking
 * to the application. All variables will be allocated statically during
 * compile time.
 *  Set USE_MALLOC to 1 to allow FAT to use psp_malloc() to allocate
 * memory for variables and cache. USE_MALLOC will also allow setting
 * max_volumes, max_files and max_tasks run-time which makes it possible
 * to build FAT as a separate library. In this case the application will
 * need to be compiled with this very same CONFIG file.
 *
 ***************************************************************************/
 #define USE_MALLOC        0


/****************************************************************************
 *
 * volumes definitions
 *
 ***************************************************************************/
 #define FAT_MAXVOLUME     2        /* maximum number of volumes */

// >>>CONFIG original FN_MAXTASK value was 2.  GJS 06-July-2016
// GJS: This determines how many tasks can have access to the file system at one time.  For Zebra,
// there are only 5 tasks that access it right now: Task_MainLoop, TaskEepromMgr,
// TaskSetPointTransferMgr, TFTP server, IMP processor tasks.  But we'll add 1 extra in case we add a new
// task, but forget to update this -- don't want to waste hours trying to figure it out!
 #define FAT_MAXTASK       8     // Was 6. Changed to 8 per Greg's "hcc.iar" file   /* maximum number of tasks */
// >>>CONFIG End.

 #if !USE_MALLOC
  #define FN_MAXVOLUME     FAT_MAXVOLUME
  #define FN_MAXTASK       FAT_MAXTASK
 #endif

// >>>CONFIG Was 256.  22-Sep-2016 GJS.
// >>>Changed to 129 per Greg's hcc.iar file  09-Mar-2017 RLH
#if 0
#define FN_MAXPATHNAME    129      /* maximum length of short filename with full path */
#endif

/* definitionS for short filenames */
 #define FN_MAXSNAME     8          /*  8 byte name  */
 #define FN_MAXSEXT      3          /*  3 byte extension  */

 #if F_LONGFILENAME
  #define FN_MAXLNAME    128                                    /* maximum length of long filename */
  #define FN_MAXNAME     FN_MAXLNAME                            /* maximum length of long filename */
  #define FN_MAXPATHNAME 129                                    /* maximum length of long filename with full path */
 #else
  #define FN_MAXNAME     ( FN_MAXSNAME + FN_MAXSEXT + 2 )       /* maximum length of short filename */
  #define FN_MAXPATHNAME 256                                    /* maximum length of short filename with full path */
 #endif

 #if FN_MAXPATHNAME < FN_MAXNAME
  #error "FN_MAXPATHNAME mustn't be less than FN_MAXNAME"
 #endif

// >>>END CONFIG

 #define FN_CURRDRIVE      0 /* setting the current drive at startup (-1 means no default current drive)*/

 #define F_PATH_SEPARATOR  '/'    /* set this to '\\' for FAT to use backslash as the pathname separator character */

 #define F_DRIVE_SEPARATOR ':'    /* drive name separator character in full pathnames */


/****************************************************************************
 *
 * Set F_FILE_CHANGED_EVENT to 1 if want event about file state changed
 *
 ***************************************************************************/

 #define F_FILE_CHANGED_EVENT 0


/****************************************************************************
 *
 * set F_SUPPORT_TI64K to 1 when TI DSP is used.
 *
 ***************************************************************************/

 #define F_SUPPORT_TI64K 0


/****************************************************************************
 *
 * set USE_TASK_SEPARATED_CWD to 1 (default) if every task need separated
 * current working folder.
 *
 ***************************************************************************/

 #define USE_TASK_SEPARATED_CWD 1


/****************************************************************************
 *
 * Close bracket for non CAPI
 *
 ***************************************************************************/

#else /* #if FN_CAPI_USED */


/****************************************************************************
 * Don't change this line - USE_MALLOC isn't supported with CAPI
 ***************************************************************************/
 #define USE_MALLOC    0

 #include "config_capi.h"

 #define FAT_MAXVOLUME FN_MAXVOLUME
/****************************************************************************
 * Don't change this line - FN_LIBRARY_BUILD isn't supported with CAPI
 ***************************************************************************/
 #define FN_LIBRARY_BUILD 0

#endif /* #elif FN_CAPI_USED */


/****************************************************************************
 *
 * Common defines (for non CAPI and CAPI)
 *
 ***************************************************************************/
#if 0
#if F_LONGFILENAME || HCC_UNICODE
// >>>CONFIG Was 255.  22-Sep-2016 GJS.
 #define FN_MAXLNAME (FN_MAXPATHNAME-1)                                       /* maximum length of long filename */
// >>>END CONFIG
// #define FN_MAXNAME  FN_MAXLNAME                               /* maximum length of long filename */
#else
 #define FN_MAXNAME  ( F_MAXSNAME + F_MAXSEXT + 2 )            /* maximum length of short filename */
#endif
#endif

#if FN_MAXPATHNAME < FN_MAXNAME
 #error "FN_MAXPATHNAME mustn't be less than FN_MAXNAME"
#endif


#if !USE_MALLOC
// >>>CONFIG original: #define F_MAXFILES  3, tiger project used 6.  6/6/2013 cjv.
// I believe only 7 files will ever be, at most, open at once: Datalog, EEPROM simulation, ActivityLog,
// uSD trace, USB trace, Set Points upload/download, & TFTP read or write.  However, I added a few more
// for future use.
 #define F_MAXFILES        9    /* maximum number of files */
// >>>CONFIG End.
#endif

#define F_MAXSEEKPOS       8    /* number of division of fast seeking */


/* F_DEF_SECTOR_SIZE is the default sector size which is always 512 */
#define F_DEF_SECTOR_SIZE  512

/* maximum supported sector size */
#define F_MAX_SECTOR_SIZE  512


// >>>CONFIG Both caches were 1.  06-Jul-2016 GJS.
/* Enable FAT caching */
#define FATCACHE_ENABLE    1

/* Enable directory caching - effective only when F_LONGFILENAME is set also */
#define DIRCACHE_ENABLE    1
// >>>CONFIG END

/* define of allocation of faster searching mechanism on big FAT32 volumes */
#define FATBITFIELD_ENABLE 0
#if FATBITFIELD_ENABLE && !USE_MALLOC
 #error "FATBITFIELD_ENABLE requires USE_MALLOC"
#endif


// >>>CONFIG Was 1.  06-Jul-2016 GJS.
#define WR_DATACACHE_SIZE 8 /* min. 1 !!!! */
// >>>CONFIG END


/* Set F_CLUSTERBUFFER to 1 to allocate a dedicated cluster buffer for speeding
 * up overwriting big files in SAFEFAT mode. When MALLOC isn't used the actual
 * size of this buffer for each volume is determined by F_N_CLUSTERBUFFERx - see below. */
#define F_CLUSTERBUFFER   0


/****************************************************************************
 *
 * Last access date
 *
 ***************************************************************************/

#define F_UPDATELASTACCESSDATE 0

/* it defines if a file is opened for read to update lastaccess time */


/****************************************************************************
 *
 * Opened file size
 *
 ***************************************************************************/

#define F_FINDOPENFILESIZE 0

/* set F_FINDOPENFILESIZE to 0 if filelength needs to return with 0 for an opened file  */
/* other case filelength functions can return with opened file length also */


/****************************************************************************
 *
 * if Safe FAT is used
 *
 ***************************************************************************/

#define SAFEFAT 0


/****************************************************************************
 *
 * if Non-Safe (normal) FAT is used
 *
 ***************************************************************************/

#define NONSAFEFAT 1


/****************************************************************************
 *
 * F_DELETE_CONTENT can be set to 1 when f_delete_content function is needed
 * to be used. This function delete file content from the disk (depending
 * on media type).
 *
 ***************************************************************************/

#define F_DELETE_CONTENT 0


/****************************************************************************
 *
 * Set F_VOLNAME_SUPPORT to enable f_setvolname() and f_getvolname() calls
 * and the use of named volumes.
 *
 ***************************************************************************/

#define F_VOLNAME_SUPPORT 0


/****************************************************************************
 *
 * Set F_SHIFT_JIS_SUPPORT to enable SHIFT_JIS character encoding in file
 * and directory names
 *
 ***************************************************************************/

#define F_SHIFT_JIS_SUPPORT 0

#if F_SHIFT_JIS_SUPPORT && F_LONGFILENAME && !HCC_UNICODE
 #error "HCC_UNICODE is required with F_SHIFT_JIS_SUPPORT and F_LONGFILENAME"
#endif


/****************************************************************************
 *
 *  Volume-dependent configuration templates for up to 4 volumes based on the
 * actual value of FAT_MAXVOLUME.
 *  If more volumes would be required the user is advised to add more volume-
 * dependent settings based on the existing templates.
 ***************************************************************************/

/* Volume #1 is always present */
#define F_SZ_MAX_SECTOR1 512
#if F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR1
 #error "F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR1"
#endif

// >>>CONFIG original: Blocks1 was 4; ReadAhead1 and DirCache_Sectors1 were 8; CLUSTERBUFFER1 was 8.  06-Jul-2016 GJS.
#if FATCACHE_ENABLE
 #define F_N_FATCACHE_BLOCKS1    1
 #define F_N_FATCACHE_READAHEAD1 1    /* max. 256 depending on F_MAX_SECTOR_SIZE */
#endif
#if DIRCACHE_ENABLE
 #define F_N_DIRCACHE_SECTORS1   1    /* max. 32 (<=max. cluster size) */
#endif


/* No. of sectors buffered when copying clusters
 * set this to bigger than 1 to speed up overwriting big files in SAFEFAT mode */
#define F_N_CLUSTERBUFFER1 1
// >>>CONFIG END


#if FAT_MAXVOLUME >= 2

/* Volume #2 */
 #define F_SZ_MAX_SECTOR2 512
 #if F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR2
  #error "F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR2"
 #endif

// >>>CONFIG original: Blocks2 was 4; ReadAhead2 and DirCache_Sectors2 were 8.  06-Jul-2016 GJS.
#if FATCACHE_ENABLE
  #define F_N_FATCACHE_BLOCKS2    1
  #define F_N_FATCACHE_READAHEAD2 1
 #endif
 #if DIRCACHE_ENABLE
  #define F_N_DIRCACHE_SECTORS2   1
 #endif
// >>>CONFIG END

 #define F_N_CLUSTERBUFFER2       1
#endif /* #if FAT_MAXVOLUME >= 2 */


#if FAT_MAXVOLUME >= 3

/* Volume #3 */
 #define F_SZ_MAX_SECTOR3 2048
 #if F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR3
  #error "F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR3"
 #endif
 #if FATCACHE_ENABLE
  #define F_N_FATCACHE_BLOCKS3    4
  #define F_N_FATCACHE_READAHEAD3 8
 #endif
 #if DIRCACHE_ENABLE
  #define F_N_DIRCACHE_SECTORS3   8
 #endif

 #define F_N_CLUSTERBUFFER3       1
#endif /* #if FAT_MAXVOLUME >= 3 */


#if FAT_MAXVOLUME >= 4

/* Volume #4 */
 #define F_SZ_MAX_SECTOR4 512
 #if F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR4
  #error "F_MAX_SECTOR_SIZE < F_SZ_MAX_SECTOR4"
 #endif
 #if FATCACHE_ENABLE
  #define F_N_FATCACHE_BLOCKS4    1
  #define F_N_FATCACHE_READAHEAD4 1
 #endif
 #if DIRCACHE_ENABLE
  #define F_N_DIRCACHE_SECTORS4   1
 #endif

 #define F_N_CLUSTERBUFFER4       1
#endif /* #if FAT_MAXVOLUME >= 4 */


/****************************************************************************
 *
 * end of config_fat.h
 *
 ***************************************************************************/

#endif /* _CONFIG_FAT_H_ */


