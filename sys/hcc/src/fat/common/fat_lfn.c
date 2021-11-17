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
#include "fat.h"
#include "fat_m.h"
#include "fat_common.h"

#include "../../psp/include/psp_string.h"
#include "../../psp/include/psp_alloc.h"


#if LFN_ENABLE


/****************************************************************************
 *
 * THIS MODULE IS FOR FAT WITH LONG FILE NAMES
 * PLEASE CHECK API_FAT.H FOR LFN_ENABLE DECLARATION
 *
 ***************************************************************************/

 #include "../../version/ver_fat.h"
 #if VER_FAT_MAJOR != 8
  #error "VER_FAT_MAJOR invalid"
 #endif
 #if VER_FAT_MINOR != 17
  #error "VER_FAT_MINOR invalid"
 #endif

 #include "../../version/ver_psp_alloc.h"
 #if VER_PSP_ALLOC_MAJOR != 1
  #error Incompatible PSP_ALLOC version number!
 #endif

 #if F_SHIFT_JIS_SUPPORT
  #include "fat_shjis.h"
 #endif


/****************************************************************************
 *
 * _towchar
 *
 * convert a string into wide char format
 *
 * INPUTS
 *
 * nconv - where to convert
 * s - original string
 *
 * RETURNS
 *
 * wide char string
 *
 ***************************************************************************/

 #if HCC_UNICODE
wchar * _towchar ( wchar * nconv, const char * s )
{
  uint32_t       idx;
  uint32_t       len;
  unsigned char  ch;

  if ( f_ascii_to_unicode != NULL )
  {
    for ( idx = 0u ; idx < FN_MAXPATHNAME - 1u ; idx++ )
    {
      if ( *s == 0 )
      {
        nconv[idx] = 0;
        break;
      }

      if ( !f_ascii_to_unicode( &nconv[idx], s, &len ) )
      {
        s = &s[len];
      }
      else
      {
        /* conversion failed, we return an empty string - this will make any caller function fail */
        nconv[0] = 0;
        break;
      }
    } /* for ... */
  }
  else
  {
    for ( idx = 0u ; idx < FN_MAXPATHNAME - 1u ; idx++ )
    {
      ch = (unsigned char)*s++;
      if ( !ch )
      {
        break;
      }

      nconv[idx] = ch;
    } /* for ... */

    nconv[idx] = 0;   /* terminates it */
  }

  return nconv;
} /* _towchar */
 #endif /* if HCC_UNICODE */


/****************************************************************************
 *
 * _fromwchar
 *
 * convert a wide char format to string
 *
 * INPUTS
 *
 * s - destination string
 * nconv - original wide char string
 *
 * RETURNS
 *
 * wide char string
 *
 ***************************************************************************/

 #if HCC_UNICODE
static char * _fromwchar ( char * s, wchar * nconv )
{
  uint32_t  idx;
  uint32_t  left;
  wchar     wch;

  if ( f_unicode_to_ascii != NULL )
  {
    for ( idx = 0u ; idx < FN_MAXPATHNAME - 1u ; idx++ )
    {
      wch = *nconv++;
      if ( wch == 0u )
      {
        break;
      }

      left = ( FN_MAXPATHNAME - 1u ) - idx;
      if ( !f_unicode_to_ascii( s, wch, &left ) )
      {
        s = &s[left];
      }
      else
      {
        break;
      }
    }
  } /* if ( f_unicode_to_ascii != NULL ) */
  else
  {
    for ( idx = 0u ; idx < FN_MAXPATHNAME - 1u ; idx++ )
    {
      wch = *nconv++;
      if ( wch == 0u )
      {
        break;
      }

      *s++ = (char)wch;
    }
  }

  *s = 0; /* terminates it */
  return s;
} /* _fromwchar */
 #endif /* if HCC_UNICODE */


/****************************************************************************
 *
 * _f_invalidetedir
 *
 * invalidate directory sectors.
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * none
 *
 ***************************************************************************/
static void _f_invalidatedir ( F_VOLUME * vi )
{
 #if F_DIRCACHE
  vi->dircache_start = (unsigned long)-1;
 #endif
  vi->direntrysector = (unsigned long)-1;
}


/****************************************************************************
 *
 * _f_getdirsector
 *
 * read a directory sector
 *
 * INPUTS
 *
 * vi - volume pointer
 * sector - which sector is needed
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_getdirsector ( F_VOLUME * vi, unsigned long sector )
{
  int  ret = F_NO_ERROR;

  if ( vi->direntrysector != sector )
  {
    ret = _f_readsector( vi, vi->direntry, sector, 1 );
    if ( !ret )
    {
      vi->direntrysector = sector;
    }
    else
    {
      vi->direntrysector = (unsigned long)( -1 );
    }
  }

  return ret;
} /* _f_getdirsector */



/****************************************************************************
 *
 * _f_writedirsector
 *
 * Write directory sector, which was last read
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_writedirsector ( F_VOLUME * vi )
{
 #if NONSAFEFAT
  int  ret;
 #endif

  if ( vi->direntrysector != (unsigned long)( -1 ) )
  {
 #if F_DIRCACHE
    if ( vi->direntrysector - vi->dircache_start < vi->dircache_size )
    {
      (void)psp_memcpy( vi->dircache + ( ( ( vi->direntrysector ) - ( vi->dircache_start ) ) * vi->bootrecord.bytes_per_sector )
                       , vi->direntry, vi->bootrecord.bytes_per_sector );
    }

 #endif

 #if NONSAFEFAT
    NONSAFEVOLUME
    {
      ret = _f_writesector( vi, vi->direntry, vi->direntrysector, 1 );
      if ( ret != F_NO_ERROR )
      {
        _f_invalidatedir( vi );
      }

      return ret;
    }
 #endif

 #if SAFEFAT
    SAFEVOLUME
    {
      return F_NO_ERROR;
    }
 #endif
  }

  return F_ERR_INVALIDSECTOR;
} /* _f_writedirsector */


/****************************************************************************
 *
 * _f_flushdirsector
 *
 * writes out the modified directory sector
 *
 * INPUTS
 *
 * p_vi - volume pointer
 * p_file - handle for directory
 *
 * RETURNS
 *
 * F_NO_ERROR on success or an error code otherwise
 *
 ***************************************************************************/
static int32_t _f_flushdirsector ( F_VOLUME * vi, FN_FILEINT * p_file )
{
  int32_t  ret;

  ret = F_NO_ERROR;

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
  #if F_DIRCACHE
    ret = _f_writesector( vi, vi->dircache + ( ( ( p_file->pos.sector ) - ( vi->dircache_start ) ) * vi->bootrecord.bytes_per_sector )
                         , p_file->pos.sector, 1 );
  #else
    ret = _f_writesector( vi, p_file->data, p_file->pos.sector, 1 );
  #endif

    if ( ret != F_NO_ERROR )
    {
      _f_invalidatedir( vi );
    }
  }
 #else
  (void)vi;
 #endif /* #else NONSAFEFAT */

  p_file->modified = 0;

  return ret;
} /* _f_flushdirsector */


/****************************************************************************
 *
 * _f_checknameinv
 *
 * checking filename for invalid char and/not wildcard character
 *
 * INPUTS
 *
 * lname - filename (e.g.: filename)
 * wcflag - wildcard flag, wild card needs to be checked
 *
 * RETURNS
 *
 * 0 - filename is valid
 * other - filename is invalid
 *
 ***************************************************************************/

 #define _f_checkname( lname )   _f_checknameinv( lname, 0 )
 #define _f_checknamewc( lname ) _f_checknameinv( lname, 1 )

static int _f_checknameinv ( const W_CHAR * lname, char wcflag )
{
  if ( !lname )
  {
    return 1;             /* null ptr */
  }

  if ( *lname == (W_CHAR)( F_DELETED_CHAR & 0x00ff ) )
  {
    return 1;                                                /* not allowed to start with this */
  }

  for ( ; ; )
  {
    W_CHAR  ch = *lname++;

    if ( !ch )
    {
      return 0;
    }

    if ( ( ch > 0 ) && ( ch < 0x20 ) )
    {
      return 1;
    }

    if ( wcflag )
    {
      if ( ch == '?' )
      {
        return 1;
      }

      if ( ch == '*' )
      {
        return 1;
      }
    }

    if ( ch == '|' )
    {
      return 1;
    }

    if ( ch == '<' )
    {
      return 1;
    }

    if ( ch == '>' )
    {
      return 1;
    }

    if ( ch == '/' )
    {
      return 1;
    }

    if ( ch == '\\' )
    {
      return 1;
    }

    if ( ch == ':' )
    {
      return 1;
    }

    if ( ch == 34 )
    {
      return 1;               /* " */
    }
  }
} /* _f_checknameinv */


 #if F_FILE_CHANGED_EVENT


/****************************************************************************
 *
 * _f_createfullname
 *
 * create full name
 *
 * INPUTS
 *
 * p_vi - volume pointer
 * p_fsname - pointer to F_NAME structure of which the full name will be created
 * p_buffer - where to create
 * buffersize - size of the buffer
 *
 * RETURNS
 *
 * 0 - if full name created
 * 1 - if full name didn't fit into p_buffer
 *
 ***************************************************************************/
static int _f_createfullname ( F_VOLUME * p_vi, F_NAME * p_fsname, W_CHAR * p_buffer, uint32_t buffersize )
{
  uint32_t  i;
  int       ret;
  W_CHAR    ch;

  ret = 0;

  /* adding drive letter */
  #if F_VOLNAME_SUPPORT
  if ( p_vi->a_volname[0] != 0 )
  {
    for ( i = 0u ; ( i < ( sizeof( p_vi->a_volname ) / sizeof( W_CHAR ) ) )
         && ( ret == 0 ) ; i++ )
    {
      ch = p_vi->a_volname[i];
      if ( ch == 0 )
      {
        break;
      }

      if ( buffersize < 2u )
      {
        ret = 1;
      }
      else
      {
        p_buffer[0] = ch;
        p_buffer = &p_buffer[1];            /* p_buffer++ */
        buffersize--;
      }
    }
  }
  else
  #endif /* if F_VOLNAME_SUPPORT */
  {
    if ( buffersize < 2u )
    {
      ret = 1;
    }
    else
    {
      p_buffer[0] = (W_CHAR)( p_fsname->drivenum + 'A' );
      p_buffer = &p_buffer[1];              /* p_buffer++ */
      buffersize--;
    }
  }

  if ( buffersize < 3u )
  {
    ret = 1;
  }

  if ( ret == 0 )
  {
    p_buffer[0] = (W_CHAR)F_DRIVE_SEPARATOR;
    p_buffer[1] = (W_CHAR)F_PATH_SEPARATOR;
    buffersize -= 2u;
    p_buffer = &p_buffer[2];
  }

  /* adding path */
  if ( ( ret == 0 ) && ( p_fsname->path[0] != 0 ) )
  {
    for ( i = 0u ; ( i < ( sizeof( p_fsname->path ) / sizeof( W_CHAR ) ) )
         && ( ret == 0 ) ; i++ )
    {
      ch = p_fsname->path[i];
      if ( ch == 0 )
      {
        break;
      }

      if ( buffersize < 2u )
      {
        ret = 1;
      }
      else
      {
        p_buffer[0] = ch;
        p_buffer = &p_buffer[1];            /* p_buffer++ */
        buffersize--;
      }
    }

    if ( buffersize < 3u )
    {
      ret = 1;
    }
    else
    {
      p_buffer[0] = (W_CHAR)F_PATH_SEPARATOR;
      p_buffer = &p_buffer[1];              /* p_buffer++ */
      buffersize--;
    }
  } /* if( !ret ) */

  /* adding name */
  if ( ret == 0 )
  {
    for ( i = 0u ; ( i < ( sizeof( p_fsname->lname ) / sizeof( W_CHAR ) ) )
         && ( ret == 0 ) ; i++ )
    {
      ch = p_fsname->lname[i];
      if ( ch == 0 )
      {
        break;
      }

      if ( buffersize < 2u )
      {
        ret = 1;
      }
      else
      {
        p_buffer[0] = ch;
        p_buffer = &p_buffer[1];            /* p_buffer++ */
        buffersize--;
      }
    }
  }

  /* adding terminator */
  if ( buffersize == 0u )
  {
    ret = 1;
  }
  else
  {
    p_buffer[0] = 0;
  }

  return ret;
} /* _f_createfullname */

 #endif /* F_FILE_CHANGED_EVENT */


 #if F_VOLNAME_SUPPORT


/****************************************************************************
 *
 * _f_getdrv_by_name
 *
 * return number of drive matching the given volume name
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * p_name - volume name
 *
 * RETURNS
 *
 * drive number - on success
 * -1           - otherwise
 *
 ***************************************************************************/
static int _f_getdrv_by_name ( F_MULTI * p_fm, const W_CHAR * p_name )
{
  F_VOLUME * p_vi;
  uint32_t   idx;
  int        ret;
  W_CHAR     ch;

  #if USE_MALLOC

  ret = -1;
  if ( p_fm->p_vi == NULL )
  {
    /* It is not allowed to call this function when any of the volumes is
     * already locked. It can cause deadlock. */
    (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );

    p_vi = p_filesystem->p_volumes;
    while ( ( p_vi != NULL ) && ( ret == -1 ) )
    {
      idx = 0u;
      ret = (int)p_vi->drivenum;
      (void)F_MUTEX_GET( &p_vi->mutex );
      do
      {
        ch = (W_CHAR)_f_toupper( p_vi->a_volname[idx] );
        if ( ch != (W_CHAR)_f_toupper( p_name[idx] ) )
        {
          ret = -1;
          break;
        }

        idx++;
      }
      while ( ( ch != 0 ) && ( idx <= FN_MAXPATHNAME ) );

      (void)F_MUTEX_PUT( &p_vi->mutex );

      p_vi = p_vi->p_next;
    } /* while( p_vi != NULL ) */

    (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );
  } /* if ( p_fm->p_vi == NULL ) */

  #else /* #if USE_MALLOC */

  uint32_t  volid;

  ret = 0;

  if ( p_fm->pmutex != NULL )
  {
    /* It is not allowed to call this function when any of the volumes is
     * already locked. It could cause deadlock. */
    ret = -1;
  }

  for ( volid = 0u ; ( volid < (uint32_t)FN_MAXVOLUME ) && !ret ; volid++ )
  {
    p_vi = &p_filesystem->volumes[volid];

    if ( !p_vi->driver )
    {
      /* volume isn't initialized yet */
      continue;
    }

    if ( !F_MUTEX_GET( &p_vi->mutex ) && ( p_vi->state != F_STATE_NONE ) )
    {
      idx = 0u;
      do
      {
        ch = (W_CHAR)_f_toupper( p_vi->a_volname[idx] );
        if ( ch != (W_CHAR)_f_toupper( p_name[idx] ) )
        {
          idx++;
          break;
        }

        idx++;
      }
      while ( ( ch != 0 ) && ( idx < FN_MAXPATHNAME ) );

      if ( ch == (W_CHAR)_f_toupper( p_name[idx - 1u] ) )
      {
        ret = volid + 1u;
      }

      if ( F_MUTEX_PUT( &p_vi->mutex ) )
      {
        ret = -1;
      }
    } /* if !F_MUTEX_GET */
  }   /* for all volumes */

  if ( ret >= 0 )
  {
    ret--;
  }

  #endif /* #else USE_MALLOC */

  return ret;
} /* _f_getdrv_by_name */

 #endif /* F_VOLNAME_SUPPORT */


/****************************************************************************
 *
 * _f_setfsname
 *
 * convert a single string into F_NAME structure
 *
 * INPUTS
 *
 * name - combined name with drive,path,filename,extension used for source
 * fsname - where to fill this structure with separated drive,path,name,ext
 *
 * RETURNS
 *
 * 0 - if successful
 * other - if name contains invalid path or name
 *
 ***************************************************************************/
static int _f_setfsname ( F_MULTI * fm, const W_CHAR * name, F_NAME * fsname )
{
  int       drv;
  uint32_t  pathpos, namepos, idx;

 #if F_VOLNAME_SUPPORT
  W_CHAR  a_tmp[FN_MAXPATHNAME];
 #endif
  W_CHAR  ch1;

  pathpos = 0u;
  namepos = 0u;
  if ( !name[0] )
  {
    return 1;               /* no name */
  }

  for ( idx = 0u ; idx < ( FN_MAXPATHNAME - 1u ) ; idx++ )
  {
    ch1 = name[idx];
    if ( ( ch1 == 0 ) || ( ch1 == F_DRIVE_SEPARATOR )
        || ( ch1 == '/' ) || ( ch1 == '\\' ) )
    {
      break;
    }
  }

  if ( ch1 == F_DRIVE_SEPARATOR )
  {
    switch ( idx )
    {
      case 0u:

        /* no volume name or drive letter */
        return 1;

      case 1u:

        /* single-letter volume name */
        ch1 = (W_CHAR)_f_toupper( name[0] );
        if ( ( ch1 >= 'A' ) && ( ch1 <= 'Z' ) )
        {
          fsname->drivenum = ch1 - 'A';
        }
        else
        {
          return 1;
        }

        break;

      default:
 #if !F_VOLNAME_SUPPORT

        /* only single-letter volume names supported */
        return 1;
 #else

        /* normal volume name */
        psp_memcpy( a_tmp, name, idx * sizeof( ch1 ) );
        a_tmp[idx] = 0;
        drv = _f_getdrv_by_name( fm, a_tmp );
        if ( drv >= 0 )
        {
          fsname->drivenum = drv;
        }
        else
        {
          return 1;
        }

        break;
 #endif /* F_VOLNAME_SUPPORT */
    } /* switch( a ) */

    name = &name[idx + 1u];                 /* name += ( a + 1u ) */
  } /* if( ch1 == F_DRIVE_SEPARATOR ) */
  else
  {
    /* no F_DRIVE_SEPARATOR found */
    drv = fn_getdrive( fm );
    if ( drv == -1 )
    {
      return 1;
    }

    fsname->drivenum = drv;
  } /* elif( ch1 == F_DRIVE_SEPARATOR ) */

  if ( ( name[0] != '/' ) && ( name[0] != '\\' ) )
  {
 #if HCC_UNICODE
    if ( fn_wgetdcwd( fm, fsname->drivenum, fsname->path, FN_MAXPATHNAME ) )
    {
      return 1;                                                                 /* error */
    }

 #else
    if ( fn_getdcwd( fm, fsname->drivenum, fsname->path, FN_MAXPATHNAME ) )
    {
      return 1;                                                                /* error */
    }

 #endif
    for ( pathpos = 0 ; fsname->path[pathpos] ; )
    {
      fsname->path[pathpos] = fsname->path[pathpos + 1];       /* remove starting dir separator */
      pathpos++;
    }

    pathpos--;
  }

  for ( ; ; )
  {
    W_CHAR  ch2 = *name++;

    if ( !ch2 )
    {
      break;
    }

    if ( ch2 == ':' )
    {
      return 1;                /* not allowed */
    }

    if ( ( ch2 == '/' ) || ( ch2 == '\\' ) )
    {
      if ( pathpos )
      {
        if ( fsname->path[pathpos - 1] == '/' )
        {
          return 1;                                         /* not allowed double  */
        }

        if ( fsname->path[pathpos - 1] == '\\' )
        {
          return 1;                                          /* not allowed double  */
        }

        if ( pathpos >= FN_MAXPATHNAME - 2 )
        {
          return 1;                                  /* path too long */
        }

        fsname->path[pathpos++] = F_PATH_SEPARATOR;
      }

      /* remove end spaces */
      for ( ; namepos ; )
      {
        if ( fsname->lname[namepos - 1] != ' ' )
        {
          break;
        }

        namepos--;                /* remove end spaces */
      }

      for ( idx = 0 ; idx < namepos ; idx++ )
      {
        if ( pathpos >= FN_MAXPATHNAME - 2 )
        {
          return 1;                                  /* path too long */
        }

        fsname->path[pathpos++] = fsname->lname[idx];
      }

      namepos = 0u;
      continue;
    }

    if ( namepos >= F_MAXLNAME - 2 )
    {
      return 1;                              /* name too long */
    }

    fsname->lname[namepos++] = ch2;
  }

  fsname->lname[namepos] = 0;   /* terminates it */
  fsname->path[pathpos] = 0;    /* terminates it */

  /* remove end spaces */
  for ( ; namepos ; )
  {
    if ( fsname->lname[namepos - 1] != ' ' )
    {
      break;
    }

    fsname->lname[namepos - 1] = 0;   /* remove end spaces */
    namepos--;
  }

  if ( !namepos )
  {
    return 2;               /* no name */
  }

  return 0;
} /* _f_setfsname */


/****************************************************************************
 *
 * _f_getfilename
 *
 * create a complete filename from name and extension
 *
 * INPUTS
 *
 * dest - where to store filename
 * name - name of the file
 * ext - extension of the file
 *
 ***************************************************************************/
static void _f_getfilename ( W_CHAR * dest, char * name, char * ext )
{
  int  a, len;

  for ( len = a = F_MAXSNAME ; a ; a--, len-- )
  {
    if ( name[a - 1] != ' ' )
    {
      break;
    }
  }

  for ( a = 0 ; a < len ; a++ )
  {
    *dest++ = *name++;
  }


  for ( len = a = F_MAXSEXT ; a ; a--, len-- )
  {
    if ( ext[a - 1] != ' ' )
    {
      break;
    }
  }

  if ( len )
  {
    *dest++ = '.';
  }

  for ( a = 0 ; a < len ; a++ )
  {
    *dest++ = *ext++;
  }

  *dest = 0; /* terminateit */
} /* _f_getfilename */


/****************************************************************************
 *
 * _f_strtolower_name
 *
 * convert a string into lower case, till '.'
 *
 * INPUTS
 *
 * s - input string to convert
 *
 ***************************************************************************/
static void _f_strtolower_name ( W_CHAR * s )
{
  for ( ; ; )
  {
    W_CHAR  ch = *s;
    if ( !ch )
    {
      break;
    }

    if ( ch == '.' )
    {
      break;
    }

    if ( ( ch >= 'A' ) && ( ch <= 'Z' ) )
    {
      *s = (char)( ch - 'A' + 'a' );
    }

    s++;
  }
} /* _f_strtolower_name */


/****************************************************************************
 *
 * _f_strtolower_ext
 *
 * convert a string into lower case after '.'
 *
 * INPUTS
 *
 * s - input string to convert
 *
 ***************************************************************************/
static void _f_strtolower_ext ( W_CHAR * s )
{
  /* find extension */
  for ( ; ; )
  {
    W_CHAR  ch = *s++;
    if ( !ch )
    {
      return;            /* no extension */
    }

    if ( ch == '.' )
    {
      break;
    }
  }

  for ( ; ; )
  {
    W_CHAR  ch = *s;
    if ( !ch )
    {
      break;
    }

    if ( ( ch >= 'A' ) && ( ch <= 'Z' ) )
    {
      *s = (char)( ch - 'A' + 'a' );
    }

    s++;
  }
} /* _f_strtolower_ext */


/****************************************************************************
 *
 * _f_addlfn
 *
 * add next directory entry as long filename entry, this routine will build
 * the next file name, even if its long filename or short filename
 *
 * INPUTS
 *
 * de - directory entry to add
 * plfn - pointer to lfn structure where to build
 * num - number of directory entry
 *
 ***************************************************************************/
static void _f_addlfn ( F_DIRENTRY * de, F_LFNINT * plfn, unsigned long num )
{
  F_LFN * lfn = (F_LFN *)de;
  int     pos;

  if ( ( !de->name[0] ) || ( de->name[0] == F_DELETED_CHAR ) )
  {
    plfn->state = F_LFNSTATE_INV;
    return;
  }

  if ( de->attr == F_ATTR_LFN )
  {
    if ( _f_get16bitl( lfn->clusterlo ) )
    {      /* this is always zero in lfn!! */
      plfn->state = F_LFNSTATE_INV;
      return;
    }

    pos = (int)( lfn->ord & (int)0x3f );

    if ( ( pos < 1 ) || ( pos > 20 ) )
    {
      plfn->state = F_LFNSTATE_INV;
      return;
    }

    pos--;
    pos *= 13;   /* get current char pos; */

    if ( lfn->ord & 0x40 )
    {      /* if its the end of lfn (reverse order!) */
      plfn->ord = lfn->ord;
      plfn->state = F_LFNSTATE_NEXT;
      plfn->name[pos + 13] = 0;     /* set zero terminate */
      plfn->chksum = lfn->chksum;
      plfn->start = num;
      plfn->end = num;
    }
    else
    {
      if ( plfn->chksum != lfn->chksum )
      {
        plfn->state = F_LFNSTATE_INV;
        return;
      }

      if ( plfn->state == F_LFNSTATE_NEXT )
      {
        if ( lfn->ord != ( ( plfn->ord & 0x3f ) - 1 ) )
        {         /* if not the next */
          plfn->state = F_LFNSTATE_INV;
          return;
        }

        plfn->ord = lfn->ord;
      }
      else
      {
        plfn->state = F_LFNSTATE_INV;
        return;
      }
    }

 #if HCC_UNICODE
    plfn->name[pos] = lfn->lfnhi_1;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_1;
    plfn->name[pos] = lfn->lfnhi_2;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_2;
    plfn->name[pos] = lfn->lfnhi_3;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_3;
    plfn->name[pos] = lfn->lfnhi_4;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_4;
    plfn->name[pos] = lfn->lfnhi_5;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_5;
    plfn->name[pos] = lfn->lfnhi_6;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_6;
    plfn->name[pos] = lfn->lfnhi_7;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_7;
    plfn->name[pos] = lfn->lfnhi_8;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_8;
    plfn->name[pos] = lfn->lfnhi_9;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_9;
    plfn->name[pos] = lfn->lfnhi_10;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_10;
    plfn->name[pos] = lfn->lfnhi_11;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_11;
    plfn->name[pos] = lfn->lfnhi_12;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_12;
    plfn->name[pos] = lfn->lfnhi_13;
    plfn->name[pos] <<= 8;
    plfn->name[pos++] |= lfn->lfn_13;
 #else /* if HCC_UNICODE */
    plfn->name[pos++] = (W_CHAR)lfn->lfn_1;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_2;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_3;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_4;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_5;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_6;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_7;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_8;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_9;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_10;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_11;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_12;
    plfn->name[pos++] = (W_CHAR)lfn->lfn_13;
 #endif /* if HCC_UNICODE */
  }
  else
  {   /* check sum check */
    if ( plfn->state == F_LFNSTATE_NEXT )
    {
      if ( ( plfn->ord & 0x3f ) == 1 )
      {
        unsigned char  chksum = 0;
        int            a;

        for ( a = 0 ; a < 8 ; a++ )
        {
          chksum = (unsigned char)( ( ( ( chksum & 1 ) << 7 ) | ( ( chksum & 0xfe ) >> 1 ) ) + de->name[a] );
        }

        for ( a = 0 ; a < 3 ; a++ )
        {
          chksum = (unsigned char)( ( ( ( chksum & 1 ) << 7 ) | ( ( chksum & 0xfe ) >> 1 ) ) + de->ext[a] );
        }

        if ( ( chksum & 0x00ff ) == plfn->chksum )     /* 0x00ff because of DSPs */
        {
          plfn->state = F_LFNSTATE_LFN;
          plfn->end = num;
          return;
        }
      }
    }

    plfn->start = plfn->end = num; /* only short name */

    _f_getfilename( (W_CHAR *)plfn->name, (char *)de->name, (char *)de->ext );

    if ( de->ntres & NTRES_SL_NAME )
    {
      _f_strtolower_name( plfn->name );
    }

    if ( de->ntres & NTRES_SL_EXT )
    {
      _f_strtolower_ext( plfn->name );
    }

    plfn->state = F_LFNSTATE_SFN;
  }
} /* _f_addlfn */


/****************************************************************************
 *
 * _f_lock_resfile
 *
 * allocates the reserved file descriptor for internal use
 *
 * RETURNS
 *
 * pointer to p_filesystem->res_file
 *
 ***************************************************************************/
static FN_FILEINT * _f_lock_resfile ( void )
{
  FN_FILEINT * ret;

 #if USE_MALLOC
  unsigned char * p_save_data;
  F_POS         * p_save_pos;
  #if SAFEFAT
  unsigned char * p_save_s_buffer1;
  unsigned char * p_save_s_buffer2;
  #endif
 #endif

  (void)F_MUTEX_GET( &p_filesystem->g_resfile_mutex );
  ret = &p_filesystem->res_files[0];

 #if USE_MALLOC
  p_save_data = ret->data;
  p_save_pos = ret->WrDataCache.pos;
  #if SAFEFAT
  p_save_s_buffer1 = ret->s_cfo.buffer;
  p_save_s_buffer2 = ret->s_cfn.buffer;
  #endif
 #endif
  (void)psp_memset( ret, 0, sizeof( FN_FILEINT ) );
 #if USE_MALLOC
  ret->data = p_save_data;
  ret->WrDataCache.pos = p_save_pos;
  #if SAFEFAT
  ret->s_cfo.buffer = p_save_s_buffer1;
  ret->s_cfn.buffer = p_save_s_buffer2;
  #endif
 #endif

  ret->mode = FN_FILE_LOCKED;

  return ret;
} /* _f_lock_resfile */


/****************************************************************************
 *
 * _f_unlock_resfile
 *
 * releases the reserved file descriptor
 *
 * RETURNS
 *
 * pointer to p_filesystem->res_file
 *
 ***************************************************************************/
static void _f_unlock_resfile ( FN_FILEINT * p_file )
{
  p_file->mode = FN_FILE_CLOSE;
  (void)F_MUTEX_PUT( &p_filesystem->g_resfile_mutex );
} /* _f_unlock_resfile */


 #if USE_MALLOC


/****************************************************************************
 *
 * _f_getintfile
 *
 * allocate an internal file handler
 *
 * INPUTS
 *
 * p_vi - volume pointer
 * drivenum - FN_FILEINT.drivenum will be set to this value
 *
 * RETURNS
 *
 * internal file pointer if successful
 * zero if there was no free file pointer (see F_MAXFILES)
 *
 ***************************************************************************/
static FN_FILEINT * _f_getintfile ( F_VOLUME * p_vi, uint32_t drivenum )
{
  uintptr_t       idx;
  uint32_t        found;
  uint32_t        new_size;
  uint32_t        sz_data;
  FN_FILE_TABLE * p_new_table;
  FN_FILEINT    * p_file;
  uint8_t       * p_buf;

  unsigned char * p_save_data;
  F_POS         * p_save_pos;

  #if SAFEFAT
  unsigned char * p_save_s_buffer1;
  unsigned char * p_save_s_buffer2;
  #endif

  p_file = NULL;
  if ( !F_MUTEX_GET( &g_fatmutex ) )
  {
    found = 0u;
    for ( idx = 0u ; idx < (uintptr_t)p_filesystem->max_files ; idx++ )
    {
      p_file = p_filesystem->p_file_table[idx].p_file;
      if ( p_file == NULL )
      {
        found = 1u;
      }
      else
      {
        if ( p_file->mode == FN_FILE_CLOSE )
        {
          found = 1u;
        }
      }

      if ( found )
      {
        break;
      }
    } /* for( 0 .. p_filesystem->max_files ) */

    if ( !found && ( idx < N_MALLOC_MAXFILES ) )
    {
      /* no free handle found, but *p_file_table didn't reach its maximum size yet */
      new_size = idx << 2;
      if ( new_size > N_MALLOC_MAXFILES )
      {
        new_size = N_MALLOC_MAXFILES;
      }

      p_new_table = psp_malloc( sizeof( FN_FILE_TABLE ) * new_size );
      if ( p_new_table != NULL )
      {
        psp_memset( p_new_table, 0, sizeof( FN_FILE_TABLE ) * new_size );
        psp_memcpy( p_new_table, p_filesystem->p_file_table, sizeof( FN_FILE_TABLE ) * idx );
        psp_free( p_filesystem->p_file_table );
        p_filesystem->p_file_table = p_new_table;
        p_filesystem->max_files = new_size;
        p_file = NULL;
        found = 1u;
      }
    }

    if ( found && ( p_file != NULL ) )
    {
      if ( p_file->sz_data < p_vi->sz_max_sector )
      {
        /* we found a closed file but its buffers are too small, se we free it and
         * set p_file to NULL -> the next block will allocate a new handle */
        p_filesystem->p_file_table[idx].p_file = NULL;
        psp_free( p_file );
        p_file = NULL;
      }
      else
      {
        p_save_data = p_file->data;
        p_save_pos = p_file->WrDataCache.pos;
        sz_data = p_file->sz_data;
  #if SAFEFAT
        p_save_s_buffer1 = p_file->s_cfo.buffer;
        p_save_s_buffer2 = p_file->s_cfn.buffer;
  #endif
        psp_memset( p_file, 0, sizeof( FN_FILEINT ) );

        p_file->data = p_save_data;
        p_file->WrDataCache.pos = p_save_pos;
        p_file->sz_data = sz_data;
  #if SAFEFAT
        p_file->s_cfo.buffer = p_save_s_buffer1;
        p_file->s_cfn.buffer = p_save_s_buffer2;
  #endif
      } /* if( p_file->sz_data < p_vi->sz_max_sector ) */
    }   /* if( p_file != NULL ) */

    if ( found && ( p_file == NULL ) )
    {
  #if SAFEFAT
      p_buf = psp_malloc( sizeof( FN_FILEINT ) + sizeof( F_POS ) * WR_DATACACHE_SIZE + 3u * p_vi->sz_max_sector );
  #else
      p_buf = psp_malloc( sizeof( FN_FILEINT ) + sizeof( F_POS ) * WR_DATACACHE_SIZE + p_vi->sz_max_sector );
  #endif

      if ( p_buf != NULL )
      {
        p_file = (FN_FILEINT *)p_buf;
        psp_memset( p_buf, 0, sizeof( FN_FILEINT ) );
        p_buf = &p_buf[sizeof( FN_FILEINT )];

        p_file->data = (unsigned char *)p_buf;
        p_file->sz_data = p_vi->sz_max_sector;
        p_buf = &p_buf[p_vi->sz_max_sector];

        p_file->WrDataCache.pos = (F_POS *)p_buf;
        p_buf = &p_buf[sizeof( F_POS ) * WR_DATACACHE_SIZE];

  #if SAFEFAT
        p_file->s_cfo.buffer = p_buf;
        p_buf = &p_buf[p_vi->sz_max_sector];

        p_file->s_cfn.buffer = p_buf;
  #endif

        p_filesystem->p_file_table[idx].p_file = p_file;        /* put the new file pointer into *p_file_table */
      } /*if( p_buf != NULL ) */
    } /* if( ( idx < p_filesystem->max_files ) && ( p_file == NULL ) ) */

    if ( p_file != NULL )
    {
      if ( found )
      {
        p_file->file.reference = (void *)( ( p_filesystem->drvbldnum << F_MAXFILES_SHIFT ) + idx );
        p_file->drivenum = (int)drivenum;         /* for avoiding accidental deletion when other volumes are deleted */
        p_file->mode = FN_FILE_LOCKED;            /* for avoiding reentrancy */
      }
      else
      {
        p_file = NULL;
      }
    }

    (void)F_MUTEX_PUT( &g_fatmutex );
  } /* if ( !F_MUTEX_GET( &g_fatmutex ) ) */

  return p_file;
} /* _f_getintfile */

 #else /* #if USE_MALLOC */


/****************************************************************************
 *
 * _f_getintfile
 *
 * allocate an internal file handler
 *
 * INPUTS
 *
 * p_vi - volume pointer (ignored in the !USE_MALLOC version of _f_getintfile)
 *
 * RETURNS
 *
 * internal file pointer if successful
 * zero if there was no free file pointer (see F_MAXFILES)
 *
 ***************************************************************************/
static FN_FILEINT * _f_getintfile ( F_VOLUME * p_vi, uint32_t drivenum )
{
  uintptr_t  a;

  (void)p_vi;
  if ( F_MUTEX_GET( &g_fatmutex ) )
  {
    return 0;
  }

  for ( a = 0 ; a < (uintptr_t)F_MAXFILES ; a++ )
  {
    if ( p_filesystem->files[a].mode == FN_FILE_CLOSE )
    {
      FN_FILEINT * f = &p_filesystem->files[a];

      (void)psp_memset( f, 0, sizeof( FN_FILEINT ) );
      f->file.reference = (void *)( ( p_filesystem->drvbldnum << F_MAXFILES_SHIFT ) + a );

      f->drivenum = (int)drivenum;      /* for avoiding accidental deletion when other volumes are deleted */
      f->mode = FN_FILE_LOCKED;         /* for avoiding reentrancy */

      (void)F_MUTEX_PUT( &g_fatmutex );

      return f;
    }
  }

  (void)F_MUTEX_PUT( &g_fatmutex );

  return 0;         /* no more file could be opened  */
} /* _f_getintfile */

 #endif /* #else USE_MALLOC */


/****************************************************************************
 *
 * _f_opendir
 *
 * open a directory as file
 *
 * INPUTS
 *
 * vi - volumeinfo
 * drivenum - on which drive
 * cluster - directory start cluster
 *
 * RETURNS
 *
 * file pointer or zero if any error
 *
 ***************************************************************************/
static FN_FILEINT * _f_opendir ( F_VOLUME * vi, int drivenum, unsigned long cluster )
{
  FN_FILEINT * p_file;

 #if F_DIRCACHE
  uint32_t  n_sec;
  uint32_t  dircache_size;
 #endif

  p_file = NULL;

 #if SAFEFAT

  /* reset tmpdirchain */
  vi->safe.tmpdirchain[0] = 0;
 #endif

  p_file = _f_lock_resfile();
  if ( !p_file )
  {
    return 0;                   /* reserved file not available */
  }

  p_file->drivenum = drivenum;
  p_file->startcluster = cluster;

  _f_clustertopos( vi, p_file->startcluster, &p_file->pos );

 #if F_DIRCACHE
  {
    n_sec = ( p_file->pos.sectorend ) - ( p_file->pos.sectorbegin );
    dircache_size = vi->n_dircache_sectors * ( vi->sz_max_sector / ( vi->bootrecord.bytes_per_sector ) );
    if ( n_sec > dircache_size )
    {
      n_sec = dircache_size;
    }

    if ( ( vi->dircache_start == (unsigned long)-1 ) || ( ( p_file->pos.sector ) - ( vi->dircache_start ) >= n_sec ) )
    {
      if ( _f_readsector( vi, vi->dircache, p_file->pos.sectorbegin, (int)n_sec ) )
      {
        _f_unlock_resfile( p_file );
        return NULL;
      }

      vi->dircache_start = p_file->pos.sectorbegin;
      vi->dircache_size = n_sec;
    }
  }
 #else /* if F_DIRCACHE */
  if ( _f_readsector( vi, p_file->data, p_file->pos.sector, 1 ) )
  {
    _f_unlock_resfile( p_file );
    return NULL;
  }

 #endif /* if F_DIRCACHE */

  p_file->mode = FN_FILE_RD;
  return p_file;
} /* _f_opendir */


/****************************************************************************
 *
 * _f_findin_tmpdirchain
 *
 * check if directory cluster is loggen into tmpdirchain
 *
 * INPUTS
 *
 * vi - volume info
 * f - filepointer
 *
 * RETURNS
 *
 * error code or zero if successfull
 *
 ***************************************************************************/

 #if SAFEFAT
static int _f_findin_tmpdirchain ( F_VOLUME * vi, FN_FILEINT * f )
{
  int  a;

  /* check whether next cluster is logged */
  for ( a = 0 ; a < F_MAX_TMPDIRCHAIN - 1 ; a++ )
  {
    unsigned long  tmpdircluster = vi->safe.tmpdirchain[a];

    /* zero means last entry */
    if ( !tmpdircluster )
    {
      break;
    }

    if ( tmpdircluster == f->pos.cluster )
    {
      unsigned long  nextcluster = vi->safe.tmpdirchain[a + 1];

      /* check if this is the last entry (lastentry==0) */
      if ( !nextcluster )
      {
        break;
      }

      _f_clustertopos( vi, nextcluster, &f->pos );

      /* found */
      return 1;
    }
  }

  /* not found */
  return 0;
} /* _f_findin_tmpdirchain */
 #endif /* if SAFEFAT */


/****************************************************************************
 *
 * _f_nextdirsector
 *
 * check and go to next directory sector
 *
 * INPUTS
 *
 * vi - volume info
 * f - filepointer
 *
 * RETURNS
 *
 * error code or zero if successfull
 *
 ***************************************************************************/
static int _f_nextdirsector ( F_VOLUME * vi, FN_FILEINT * f )
{
  int  ret;

  if ( ( f->relpos + sizeof( F_DIRENTRY ) ) > vi->bootrecord.bytes_per_sector )
  {
    /* less space than a whole F_DIRENTRY is left in the sector */
    if ( f->modified )
    {
      ret = _f_flushdirsector( vi, f );

      if ( ret != F_NO_ERROR )
      {
        return ret;
      }
    }

    if ( ( f->pos.sector + 1 ) == f->pos.sectorend )
    {
      if ( f->pos.cluster >= F_CLUSTER_RESERVED )
      {
        return F_ERR_INVALIDSECTOR;
      }

      if ( !f->pos.cluster )
      {
        if ( vi->mediatype == F_FAT32_MEDIA )
        {
          f->pos.cluster = vi->bootrecord.rootcluster;
        }
        else
        {
          return F_ERR_EOF;           /* root directory FAT16/FAT12 */
        }
      }

 #if SAFEFAT
      SAFEVOLUME
      {
        if ( !_f_findin_tmpdirchain( vi, f ) )
        {
          unsigned long  nextcluster;

          ret = _f_getclustervalue( vi, f->pos.cluster, &nextcluster );
          if ( ret )
          {
            return ret;                  /* not found */
          }

          if ( nextcluster == F_CLUSTER_LAST )
          {
            return F_ERR_EOF;
          }

          if ( ( nextcluster < 2 ) || ( nextcluster >= F_CLUSTER_RESERVED ) )
          {
            return F_ERR_INVALIDSECTOR;
          }

          _f_clustertopos( vi, nextcluster, &f->pos );
        }
      }
 #endif /* if SAFEFAT */

 #if NONSAFEFAT
      NONSAFEVOLUME
      {
        unsigned long  nextcluster;

        ret = _f_getclustervalue( vi, f->pos.cluster, &nextcluster );
        if ( ret )
        {
          return ret;                /* not found */
        }

        if ( nextcluster == F_CLUSTER_LAST )
        {
          return F_ERR_EOF;
        }

        if ( ( nextcluster < 2 ) || ( nextcluster >= F_CLUSTER_RESERVED ) )
        {
          return F_ERR_INVALIDSECTOR;
        }

        _f_clustertopos( vi, nextcluster, &f->pos );
      }
 #endif /* if NONSAFEFAT */
    }
    else
    {
      f->pos.sector++;
    }

 #if F_DIRCACHE
    {
      unsigned long  n = ( f->pos.sectorend ) - ( f->pos.sectorbegin );
      unsigned long  dircache_size = vi->n_dircache_sectors * ( vi->sz_max_sector / ( vi->bootrecord.bytes_per_sector ) );
      if ( n > dircache_size )
      {
        n = dircache_size;
      }

      if ( ( f->pos.sector ) - ( vi->dircache_start ) >= n )
      {
        if ( f->pos.sectorbegin + n > f->pos.sector )
        {
          if ( _f_readsector( vi, vi->dircache, f->pos.sectorbegin, (int)n ) )
          {
            return 0;
          }

          vi->dircache_start = f->pos.sectorbegin;
        }
        else
        {
          if ( _f_readsector( vi, vi->dircache, f->pos.sector, (int)n ) )
          {
            return 0;
          }

          vi->dircache_start = f->pos.sector;
        }

        vi->dircache_size = n;
      }
    }
 #else /* if F_DIRCACHE */
    ret = _f_readsector( vi, f->data, f->pos.sector, 1 );
    if ( ret )
    {
      return ret;
    }

 #endif /* if F_DIRCACHE */

    f->relpos = 0;
    f->abspos += vi->bootrecord.bytes_per_sector;
  }

  return F_NO_ERROR;
} /* _f_nextdirsector */


/****************************************************************************
 *
 * _f_seekdir
 *
 * seek into directory
 *
 * INPUTS
 *
 * vi - volumeinfo
 * p_file - filepointer
 * offset - number of directory entries
 * whence - how to seek
 *
 * RETURNS
 *
 * error code or zero if successfull
 *
 ***************************************************************************/
static int _f_seekdir ( F_VOLUME * vi, FN_FILEINT * p_file, long offset, long whence )
{
  int       ret;
  uint32_t  cur_entry, entry_per_sector, new_pos;

 #if F_DIRCACHE
  uint32_t  n_sec;
  uint32_t  dircache_size;
 #endif

  if ( ( offset == -1 ) && ( whence == FN_SEEK_CUR ) && p_file->relpos )
  {
    p_file->relpos -= sizeof( F_DIRENTRY );
    return F_NO_ERROR;
  }

  entry_per_sector = (uint32_t)vi->bootrecord.bytes_per_sector / sizeof( F_DIRENTRY );
  cur_entry = ( (uint32_t)p_file->abspos / (uint32_t)vi->bootrecord.bytes_per_sector ) * entry_per_sector;
  cur_entry = cur_entry + (uint32_t)p_file->relpos / sizeof( F_DIRENTRY );

  switch ( whence )
  {
    case FN_SEEK_CUR:
      cur_entry = (uint32_t)( cur_entry + offset );
      break;

    case FN_SEEK_SET:
      cur_entry = (uint32_t)offset;
      break;

    default:
      return F_ERR_NOTUSEABLE;
  }

  new_pos = ( cur_entry / entry_per_sector );
  cur_entry -= ( new_pos * entry_per_sector );
  new_pos *= (uint32_t)vi->bootrecord.bytes_per_sector;
  new_pos += cur_entry * sizeof( F_DIRENTRY );

  if ( p_file->modified )
  {
    ret = _f_flushdirsector( vi, p_file );

    if ( ret != F_NO_ERROR )
    {
      return ret;
    }
  }

  p_file->relpos = 0;
  p_file->abspos = 0;

  _f_clustertopos( vi, p_file->startcluster, &p_file->pos );

  for ( ; ; )
  {
    if ( new_pos < (uint32_t)vi->bootrecord.bytes_per_sector )
    {
      p_file->relpos = (unsigned long)new_pos;

 #if F_DIRCACHE
      {
        n_sec = ( p_file->pos.sectorend ) - ( p_file->pos.sectorbegin );
        dircache_size = vi->n_dircache_sectors * ( vi->sz_max_sector / ( vi->bootrecord.bytes_per_sector ) );
        if ( n_sec > dircache_size )
        {
          n_sec = dircache_size;
        }

        if ( ( p_file->pos.sector ) - ( vi->dircache_start ) >= n_sec )
        {
          if ( p_file->pos.sectorbegin + n_sec > p_file->pos.sector )
          {
            if ( _f_readsector( vi, vi->dircache, p_file->pos.sectorbegin, (int)n_sec ) )
            {
              return 0;
            }

            vi->dircache_start = p_file->pos.sectorbegin;
          }
          else
          {
            if ( _f_readsector( vi, vi->dircache, p_file->pos.sector, (int)n_sec ) )
            {
              return 0;
            }

            vi->dircache_start = p_file->pos.sector;
          }

          vi->dircache_size = n_sec;
        }
      }
 #else /* if F_DIRCACHE */
      ret = _f_readsector( vi, p_file->data, p_file->pos.sector, 1 );
      if ( ret )
      {
        return ret;
      }

 #endif /* if F_DIRCACHE */
      return F_NO_ERROR;
    }

    new_pos -= vi->bootrecord.bytes_per_sector;
    p_file->abspos += vi->bootrecord.bytes_per_sector;

    if ( ( p_file->pos.sector + 1 ) == p_file->pos.sectorend )
    {
      if ( p_file->pos.cluster >= F_CLUSTER_RESERVED )
      {
        return F_ERR_EOF;
      }

      if ( !p_file->pos.cluster )
      {
        if ( vi->mediatype == F_FAT32_MEDIA )
        {
          p_file->pos.cluster = vi->bootrecord.rootcluster;
        }
        else
        {
          return F_ERR_EOF;            /* root directory */
        }
      }

 #if SAFEFAT
      SAFEVOLUME
      {
        if ( !_f_findin_tmpdirchain( vi, p_file ) )
        {
          unsigned long  nextcluster;
          if ( _f_getclustervalue( vi, p_file->pos.cluster, &nextcluster ) )
          {
            return F_ERR_EOF;                                                                 /* not found */
          }

          if ( ( nextcluster < 2 ) || ( nextcluster >= F_CLUSTER_RESERVED ) )
          {
            return F_ERR_EOF;
          }

          _f_clustertopos( vi, nextcluster, &p_file->pos );
        }
      }
 #endif /* if SAFEFAT */

 #if NONSAFEFAT
      NONSAFEVOLUME
      {
        unsigned long  nextcluster;
        if ( _f_getclustervalue( vi, p_file->pos.cluster, &nextcluster ) )
        {
          return F_ERR_EOF;                                                               /* not found */
        }

        if ( ( nextcluster < 2 ) || ( nextcluster >= F_CLUSTER_RESERVED ) )
        {
          return F_ERR_EOF;
        }

        _f_clustertopos( vi, nextcluster, &p_file->pos );
      }
 #endif
    }
    else
    {
      p_file->pos.sector++;
    }
  }
} /* _f_seekdir */


/****************************************************************************
 *
 * _f_writedir
 *
 * write directory entry into directory
 *
 * INPUTS
 *
 * vi - volumeinfo
 * de - directory entry needs written
 * p_file - filepointer
 *
 * RETURNS
 *
 * error code or zero if successfull
 *
 ***************************************************************************/
static int _f_writedir ( F_VOLUME * vi, F_DIRENTRY * de, FN_FILEINT * p_file )
{
  int  ret;

  ret = _f_nextdirsector( vi, p_file );
  if ( ret )
  {
    return ret;
  }

 #if F_DIRCACHE
  (void)psp_memcpy( vi->dircache + ( ( ( p_file->pos.sector ) - ( vi->dircache_start ) ) * vi->bootrecord.bytes_per_sector ) + p_file->relpos
                   , (void *)de, sizeof( F_DIRENTRY ) );
  if ( p_file->pos.sector == vi->direntrysector )
  {
    (void)psp_memcpy( vi->direntry, vi->dircache + ( ( ( vi->direntrysector ) - ( vi->dircache_start ) ) * vi->bootrecord.bytes_per_sector )
                     , vi->bootrecord.bytes_per_sector );
  }

 #else
  (void)psp_memcpy( p_file->data + p_file->relpos, (void *)de, sizeof( F_DIRENTRY ) );
  if ( p_file->pos.sector == vi->direntrysector )
  {
    (void)psp_memcpy( vi->direntry + p_file->relpos, (void *)de, sizeof( F_DIRENTRY ) );
  }

 #endif

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_writede( vi, p_file->pos.sector, (unsigned short)( p_file->relpos / sizeof( F_DIRENTRY ) ), de );
    if ( ret )
    {
      return ret;
    }
  }
 #endif

  p_file->relpos += sizeof( F_DIRENTRY );

  p_file->modified = 1;

  return F_NO_ERROR;
} /* _f_writedir */


/****************************************************************************
 *
 * _f_readdir
 *
 * read next directory entry
 *
 * INPUTS
 *
 * vi - volumeinfo
 * de - where to store information
 * p_file - filepointer
 *
 * RETURNS
 *
 * error code or zero if successfull
 *
 ***************************************************************************/
static int _f_readdir ( F_VOLUME * vi, F_DIRENTRY * de, FN_FILEINT * p_file )
{
  int  ret;

  ret = _f_nextdirsector( vi, p_file );
  if ( ret )
  {
    return ret;
  }

 #if F_DIRCACHE
  (void)psp_memcpy( (void *)de, vi->dircache + ( ( ( p_file->pos.sector ) - ( vi->dircache_start ) ) * vi->bootrecord.bytes_per_sector )
                   + p_file->relpos, sizeof( F_DIRENTRY ) );
 #else
  (void)psp_memcpy( (void *)de, p_file->data + p_file->relpos, sizeof( F_DIRENTRY ) );
 #endif
  p_file->relpos += sizeof( F_DIRENTRY );

  return F_NO_ERROR;
} /* _f_readdir */


/****************************************************************************
 *
 * _f_closedir
 *
 * close a directory, and carry on error code
 *
 * INPUTS
 *
 * p_vi - volumeinfo
 * p_file - file pointer
 * errcode - error code to return
 *
 * RETURNS
 *
 * error code or zero if successfull
 *
 ***************************************************************************/
static int32_t _f_closedir ( F_VOLUME * p_vi, FN_FILEINT * p_file, int32_t errcode )
{
  int32_t  ret;

  ret = F_NO_ERROR;
  p_file->mode = FN_FILE_CLOSE;

  if ( p_file->modified )
  {
    ret = _f_flushdirsector( p_vi, p_file );
  }

  if ( errcode != F_NO_ERROR )
  {
    ret = errcode;
  }

  /* release reserved file */
  _f_unlock_resfile( p_file );

  return ret;
} /* _f_closedir */


/****************************************************************************
 *
 * _f_removelfn
 *
 * remove lfn entry from directory
 *
 * INPUTS
 *
 * vi - volumeinfo
 * drivenum - drive number
 * cluster - cluster of directory
 * lfn - long file name to remove (findfile fills starts and ends)
 *
 * RETURNS
 *
 * 0 - if successfully
 * or error code
 *
 ***************************************************************************/
static int _f_removelfn ( F_VOLUME * vi, int drivenum, unsigned long cluster, F_LFNINT * lfn )
{
  F_DIRENTRY     de;
  unsigned long  a;
  FN_FILEINT   * file;
  int            ret;

  if ( ( lfn->state != F_LFNSTATE_LFN ) && ( lfn->state != F_LFNSTATE_SFN ) )
  {
    return F_ERR_INVALIDNAME;
  }

  file = _f_opendir( vi, drivenum, cluster );
  if ( !file )
  {
    return F_ERR_INVALIDDIR;
  }

  ret = _f_seekdir( vi, file, (long)lfn->start, FN_SEEK_SET );
  if ( ret )
  {
    return _f_closedir( vi, file, ret );
  }

  for ( a = lfn->start ; a <= lfn->end ; a++ )
  {
    ret = _f_readdir( vi, &de, file );
    if ( ret )
    {
      return _f_closedir( vi, file, ret );
    }

    ret = _f_seekdir( vi, file, -1, FN_SEEK_CUR );
    if ( ret )
    {
      return _f_closedir( vi, file, ret );
    }

    de.name[0] = F_DELETED_CHAR;

    ret = _f_writedir( vi, &de, file );
    if ( ret )
    {
      return _f_closedir( vi, file, ret );
    }
  }

  return _f_closedir( vi, file, F_NO_ERROR );
} /* _f_removelfn */


/****************************************************************************
 *
 * _f_findfile
 *
 * internal function to finding file in directory entry
 *
 * INPUTS
 *
 * vi - volumeinfo structure, where to find file
 * lname - filename
 * pos - where to start searching, and contains current position
 * pde - store back the directory entry pointer
 * lfn - long file name to store info
 *
 * RETURNS
 *
 * 0 - if file was not found
 * 1 - if file was found
 *
 ***************************************************************************/
static int _f_findfile ( F_VOLUME * vi, W_CHAR * lname, F_POS * pos, F_DIRENTRY * * pde, F_LFNINT * lfn )
{
  unsigned long  denum = 0;
  W_CHAR         sname[8 + 3 + 2];
  W_CHAR         wch;

 #if F_SHIFT_JIS_SUPPORT
  uint32_t  idx;
  uint32_t  l_idx;
  uint32_t  left;
  uint32_t  shjis_1st;
  uint8_t * p_ascii_name;
  uint8_t   ascii_name[8 + 3 + 2];
  uint8_t   ch;
 #endif

  lfn->state = F_LFNSTATE_INV;
  lfn->start = (unsigned long)( -1 );
  lfn->end = (unsigned long)( -1 );
  lfn->chksum = 0u;
  lfn->name[0] = 0;

 #if F_SHIFT_JIS_SUPPORT
  psp_memset( ascii_name, 0u, sizeof( ascii_name ) );
  if ( f_unicode_to_ascii != NULL )
  {
    p_ascii_name = ascii_name;
    l_idx = 0u;
    for ( idx = 0u ; idx < sizeof( ascii_name ) - 1u ; )
    {
      wch = lname[l_idx++];
      if ( wch == 0u )
      {
        break;
      }

      left = ( sizeof( ascii_name ) - 1u ) - idx;
      if ( !f_unicode_to_ascii( (char *)p_ascii_name, wch, &left ) )
      {
        p_ascii_name = &p_ascii_name[left];
        idx += left;
      }
      else
      {
        break;
      }
    }

    shjis_1st = 0u;
    for ( idx = 0u ; idx < sizeof( ascii_name ) - 1u ; idx++ )
    {
      if ( shjis_1st == 0u )
      {
        ch = ascii_name[idx];
        if ( ch == 0u )
        {
          break;
        }

        if ( shjis_valid_1st( ch ) )
        {
          shjis_1st = (uint32_t)ch;
        }
        else
        {
          ascii_name[idx] = _f_toupper( ch );
        }
      }
      else
      {
        shjis_1st = 0u;
      }
    } /* for( idx = ... */
  }   /* if ( f_unicode_to_shjis != NULL ) */

 #endif /* F_SHIFT_JIS_SUPPORT */

  while ( pos->cluster < F_CLUSTER_RESERVED )
  {
    for ( ; pos->sector < pos->sectorend ; pos->sector++ )
    {
      F_DIRENTRY * de = (F_DIRENTRY *)( vi->direntry + sizeof( F_DIRENTRY ) * pos->pos );

      if ( _f_getdirsector( vi, pos->sector ) )
      {
        return 0;                                          /* notfound */
      }

      for ( ; pos->pos < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; de++, pos->pos++ )
      {
        unsigned int  b;

        _f_addlfn( de, lfn, denum );

        denum++;

        if ( !de->name[0] )
        {
          return 0;                                              /* empty */
        }

        if ( de->name[0] == F_DELETED_CHAR )
        {
          continue;                                        /* deleted */
        }

        if ( de->attr & F_ATTR_VOLUME )
        {
          continue;
        }

        for ( b = 0 ; ; b++ )
        {
          wch = (W_CHAR)_f_toupper( lfn->name[b] );
          if ( wch != _f_toupper( lname[b] ) )
          {
            break;                                         /* differs */
          }

          if ( !wch )
          {
            if ( pde )
            {
              *pde = de;
            }

            return 1;
          }
        }

        _f_getfilename( sname, (char *)de->name, (char *)de->ext );

        for ( b = 0 ; ; b++ )
        {
          wch = (W_CHAR)( _f_toupper( sname[b] ) & 0xffu );
 #if F_SHIFT_JIS_SUPPORT
          if ( wch != (W_CHAR)ascii_name[b] )
 #else
          if ( wch != _f_toupper( lname[b] ) )
 #endif
          {
            break;                                         /* differs */
          }

          if ( !wch )
          {
            if ( pde )
            {
              *pde = de;
            }

            return 1;
          }
        }
      }

      pos->pos = 0;
    }

    if ( !pos->cluster )
    {
      if ( vi->mediatype == F_FAT32_MEDIA )
      {
        pos->cluster = vi->bootrecord.rootcluster;
      }
      else
      {
        return 0;          /* root directory */
      }
    }

    {
      unsigned long  nextcluster;
      if ( _f_getclustervalue( vi, pos->cluster, &nextcluster ) )
      {
        return 0;                                                           /* not found */
      }

      if ( ( nextcluster < 2 ) || ( nextcluster >= F_CLUSTER_RESERVED ) )
      {
        return 0;                                                           /* eof */
      }

      _f_clustertopos( vi, nextcluster, pos );
    }
  }

  return 0;
} /* _f_findfile */


/***************************************************************************
 *
 *
 * _f_cmp_wname_short
 *
 * function for checking a name with wild card to original
 * (using short name compare rules)
 *
 * INPUTS
 *
 * wname - wild card name (e.g. *.* or ?a.*)
 * name - original name to check
 *
 * RETURNS
 *
 * 0 - if not equal
 * 1 - if equal or match
 *
 ***************************************************************************/
static int _f_cmp_wname_short ( const W_CHAR * wname, const W_CHAR * name )
{
  for ( ; ; )
  {
    W_CHAR  ch = (W_CHAR)_f_toupper( *name );
    W_CHAR  wch = (W_CHAR)_f_toupper( *wname );

    if ( ( !ch ) && ( !wch ) )
    {
      return 1;
    }

    if ( ( !wch ) && ( ch == '.' ) )
    {
      name++;
      continue;
    }

    if ( wch == ch )
    {
      name++;
      wname++;
      continue;
    }

    if ( wch == '?' )
    {
      if ( ch )
      {
        name++;
      }

      wname++;
      continue;
    }

    if ( wch == '*' )
    {
      wname++;
      wch = (W_CHAR)_f_toupper( *wname );
      wname++;
      if ( !wch )
      {
        return 1;
      }

      for ( ; ; )
      {
        ch = (W_CHAR)_f_toupper( *name );
        if ( ch == wch )
        {
          name++;
          break;
        }

        if ( ( !ch ) && ( wch == '.' ) )
        {
          break;
        }

        if ( !ch )
        {
          return 0;
        }

        name++;
      }

      continue;
    }

    return 0;
  }
} /* _f_cmp_wname_short */


/***************************************************************************
 *
 *
 * _f_cmp_wname_long
 *
 * function for checking a name with wild card to original
 * (using long name compare rules)
 *
 * INPUTS
 *
 * wname - wild card name (e.g. *.* or ?a.*)
 * name - original name to check
 *
 * RETURNS
 *
 * 0 - if not equal
 * 1 - if equal or match
 *
 ***************************************************************************/
static int32_t _f_cmp_wname_long ( const W_CHAR * wname, const W_CHAR * name )
{
  const W_CHAR * wild_wname;
  uint32_t       addr;
  uint32_t       wild_addr;
  int32_t        match;
  W_CHAR         act;
  W_CHAR         wact;
  W_CHAR         wild;
  W_CHAR         wild_end;

  wild = 0;
  wild_end = 0;
  wild_wname = NULL;
  wild_addr = 0;
  addr = 0;
  match = 1;

  while ( match != 0 )
  {
    act = (W_CHAR)_f_toupper( name[addr] );
    addr++;
    wact = (W_CHAR)_f_toupper( *wname );

    if ( act == 0 )                     /* if end of file name reached */
    {
      while ( wact == '?' || wact == '*' )
      {
        wact = *( ++wname );            /* skip '?'/'*' in wildcard name */
      }

      if ( wact )
      {
        match = 0;                      /* if anything left in wildcard name, the compare failed */
      }

      break;                            /* otherwise it was successfull */
    }

    if ( wild )                         /* if found * earlier */
    {
      if ( act == wild_end )            /* check if current character is the last character of the wildcard name */
      {
        wild = 0;
        wild_wname = wname++;
        wild_addr = addr;               /* if yes, store current positions */
      }

      continue;                         /* get next character */
    }

    if ( wact == '*' )                  /* if wildcard name is * */
    {
      wild = 1;                         /* set * found */

      while ( *wname == '*' )
      {
        ++wname;                        /* skip *-s */
      }

      wild_end = _f_toupper( *wname );
      if ( act == wild_end )            /* check for end character again */
      {
        wild = 0;
        wild_wname = wname++;
        wild_addr = addr;               /* if yes, store current positions */
      }
    } /* ( if wact == '*' ) */
    else
    {
      if ( ( *wname != '?' ) && ( wact != act ) )   /* if wildcard name compare failes and it is not ? */
      {
        if ( wild_addr )                /* check if we had earlier a * in the wildcard name */
        {
          wild = 1;
          wname = wild_wname;
          addr = wild_addr;             /* if yes, the go back to that state and try to rematch again */
        }
        else
        {
          match = 0;                    /* otherwise compare failed */
        }
      }
      else
      {
        ++wname;
      }
    }
  } /* while ( match ) */

  return match;
} /* _f_cmp_wname_long */


/****************************************************************************
 *
 * _fs_findlfilewc
 *
 * internal function to finding file in directory entry with wild card
 *
 * INPUTS
 *
 * vi - volumeinfo structure, where to find file
 * lname - filename
 * pos - where to start searching, and contains current position
 * pde - store back the directory entry pointer
 * lfn - long file name structure pointer
 *
 * RETURNS
 *
 * 0 - if file was not found
 * 1 - if file was found
 *
 ***************************************************************************/
static int _f_findlfilewc ( F_VOLUME * vi, W_CHAR * lname, F_POS * pos, F_DIRENTRY * * pde, F_LFNINT * lfn )
{
  unsigned long  denum = 0;
  W_CHAR         sname[8 + 3 + 2];

  lfn->state = F_LFNSTATE_INV;
  lfn->chksum = 0u;
  lfn->name[0] = 0;

  while ( pos->cluster < F_CLUSTER_RESERVED )
  {
    for ( ; pos->sector < pos->sectorend ; pos->sector++ )
    {
      F_DIRENTRY * de = (F_DIRENTRY *)( vi->direntry + sizeof( F_DIRENTRY ) * pos->pos );

      if ( _f_getdirsector( vi, pos->sector ) )
      {
        return 0;                                          /* not found */
      }

      for ( ; pos->pos < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; de++, pos->pos++ )
      {
        _f_addlfn( de, lfn, denum );
        denum++;

        if ( !de->name[0] )
        {
          return 0;                                              /* empty */
        }

        if ( de->name[0] == F_DELETED_CHAR )
        {
          continue;                                        /* deleted */
        }

        if ( de->attr & F_ATTR_VOLUME )
        {
          continue;
        }

        if ( _f_cmp_wname_long( lname, lfn->name ) )
        {
          if ( pde )
          {
            *pde = de;
          }

          return 1;
        }

        _f_getfilename( sname, (char *)de->name, (char *)de->ext );

        {
          if ( de->ext[0] == ' ' )
          {
            int  i;
            for ( i = 0 ; sname[i] ; i++ )
            {
            }

            sname[i] = '.';
            sname[i + 1] = 0;
          }

          if ( _f_cmp_wname_short( lname, sname ) )
          {
            if ( pde )
            {
              *pde = de;
            }

            return 1;
          }
        }
      }

      pos->pos = 0;
    }

    if ( !pos->cluster )
    {
      if ( vi->mediatype == F_FAT32_MEDIA )
      {
        pos->cluster = vi->bootrecord.rootcluster;
      }
      else
      {
        return 0;          /* root directory */
      }
    }

    {
      unsigned long  nextcluster;
      if ( _f_getclustervalue( vi, pos->cluster, &nextcluster ) )
      {
        return 0;                                                           /* not found */
      }

      if ( ( nextcluster < 2 ) || ( nextcluster >= F_CLUSTER_RESERVED ) )
      {
        return 0;                                                           /* not found */
      }

      _f_clustertopos( vi, nextcluster, pos );
    }
  }

  return 0;
} /* _f_findlfilewc */


/****************************************************************************
 *
 * _f_getnextstring
 *
 * finding in a string a string until / or \ termination
 *
 * INPUTS
 *
 * dest - where to store next string
 * sou - original text
 *
 * RETURNS
 *
 * new start position in the original
 *
 ***************************************************************************/
static W_CHAR * _f_getnextstring ( W_CHAR * dest, W_CHAR * sou )
{
  for ( ; ; )
  {
    W_CHAR  ch = *sou;
    if ( !ch )
    {
      break;
    }

    sou++;
    if ( ( ch == '/' ) || ( ch == '\\' ) )
    {
      break;
    }

    *dest++ = ch;
  }

  *dest = 0;
  return sou;
} /* _f_getnextstring */


/****************************************************************************
 *
 * isonlydotsandspaces
 *
 * check whether filename is only spaces and/or dots
 *
 * INPUTS
 *
 * lname - original long file name
 *
 * RETURNS
 *
 * true if it contains only dots and/or spaces
 * false if any other character
 *
 ***************************************************************************/
static int isonlydotsandspaces ( W_CHAR * lname )
{
  for ( ; ; )
  {
    W_CHAR  ch = *lname++;
    if ( !ch )
    {
      return 1;            /* only dots and/or spaces */
    }

    if ( ch == ' ' )
    {
      continue;
    }

    if ( ch != '.' )
    {
      return 0;                /* not only dots and spaces */
    }
  }
} /* isonlydotsandspaces */


/****************************************************************************
 *
 * isonlydotordoubledots
 *
 * check whether filename is only dot or double dot
 *
 * INPUTS
 *
 * lname - original long file name
 *
 * RETURNS
 *
 * true if it contains only dot or double dot
 * false if any other character
 *
 ***************************************************************************/
static int isonlydotordoubledots ( W_CHAR * lname )
{
  if ( lname[0] != '.' )
  {
    return 0;
  }

  if ( lname[1] == 0 )
  {
    return 1;                  /* simple dot */
  }

  if ( lname[1] != '.' )
  {
    return 0;
  }

  if ( lname[2] == 0 )
  {
    return 1;                  /* double dots */
  }

  return 0;
} /* isonlydotordoubledots */


/****************************************************************************
 *
 * _f_findpath
 *
 * finding out if path is valid in F_NAME and
 * correct path info with absolute path (removes relatives)
 *
 * INPUTS
 *
 * vi - volumename
 * fsname - filled structure with path,drive
 * pos - where to start searching, and contains current position
 *
 * RETURNS
 *
 * 0 - if path was not found or invalid
 * 1 - if path was found
 *
 ***************************************************************************/
static int _f_findpath ( F_VOLUME * vi, F_NAME * fsname, F_POS * pos )
{
  W_CHAR       currname[FN_MAXPATHNAME];
  W_CHAR       oripath[FN_MAXPATHNAME];
  F_LFNINT     lfn;
  int          a;
  F_DIRENTRY * de;
  int          pathpos = 0;
  W_CHAR     * path = fsname->path;

  oripath[0] = 0;

  pos->cluster = 0u;
  _f_clustertopos( vi, 0, pos );

  for ( ; *path ; )
  {
    path = _f_getnextstring( currname, path );

    if ( ( pos->cluster == 0 ) && ( currname[0] == '.' ) && ( !currname[1] ) )
    {
      _f_clustertopos( vi, 0, pos );
      continue;
    }
    else
    {
      if ( !_f_findfile( vi, currname, pos, &de, &lfn ) )
      {
        return 0;
      }

      if ( !( de->attr & F_ATTR_DIR ) )
      {
        return 0;
      }

      _f_clustertopos( vi, _f_getdecluster( vi, de ), pos );
    }


    if ( isonlydotordoubledots( lfn.name ) )
    {
      if ( !lfn.name[1] )
      {
        continue;         /* nothing to modify */
      }
      else
      {
        if ( !pathpos )
        {
          return 0;                     /* we are at the top */
        }

        /* set back with one level */
        for ( ; pathpos ; )
        {
          pathpos--;
          if ( oripath[pathpos] == F_PATH_SEPARATOR )
          {
            break;
          }
        }
      }
    }
    else
    {
      if ( isonlydotsandspaces( lfn.name ) )
      {
        return 0;
      }

      if ( pathpos )
      {
        oripath[pathpos++] = F_PATH_SEPARATOR;
      }

      for ( a = 0 ; ; )
      {
        W_CHAR  ch = lfn.name[a++];
        if ( !ch )
        {
          break;
        }

        if ( pathpos >= FN_MAXPATHNAME - 1 )
        {
          return 0;         /* lfn.name won't fit into oripath */
        }

        oripath[pathpos++] = ch;
      }
    }
  }

  oripath[pathpos] = 0;   /* terminates it; */
  (void)psp_memcpy( (void *)( fsname->path ), oripath, sizeof( fsname->path ) );
  return 1;   /* found */
} /* _f_findpath */


 #if F_VOLNAME_SUPPORT


/****************************************************************************
 *
 * fm_setvolname
 *
 * getting the name of a volume
 *
 * INPUTS
 *
 * p_fm - multi structure pointer
 * drivenum - volume number
 * p_name - new name of the volume
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
  #if HCC_UNICODE
int fn_wsetvolname ( F_MULTI * p_fm, int drivenum, const wchar * p_name );
  #endif

int fn_setvolname ( F_MULTI * p_fm, int drivenum, const char * p_name )
{
  #if HCC_UNICODE
  wchar  a_tmp[FN_MAXPATHNAME];
  return fn_wsetvolname( p_fm, drivenum, _towchar( a_tmp, p_name ) );
}

int fn_wsetvolname ( F_MULTI * p_fm, int drivenum, const wchar * p_name )
{
  #endif /* HCC_UNICODE */
  F_VOLUME * p_vi;
  int        ret, drv;
  uint32_t   len;
  W_CHAR     a_tmp[FN_MAXPATHNAME];
  W_CHAR     ch;

  ret = F_NO_ERROR;

  if ( ( drivenum < 0 ) || ( drivenum >= FN_MAXVOLUME ) )
  {
    ret = F_ERR_INVALIDDRIVE;
  }

  if ( p_name == NULL )
  {
    ret = F_ERR_INVALIDNAME;
  }

  if ( ret == F_NO_ERROR )
  {
    for ( len = 0u ; ( len < FN_MAXPATHNAME - 1 ) && ( ret == F_NO_ERROR ) ; len++ )
    {
      ch = p_name[len];
      a_tmp[len] = ch;
      if ( !ch )
      {
        break;
      }
    }

    if ( p_name[len] )
    {
      ret = F_ERR_INVALIDNAME;
    }


    /* minimum allowed drive name length is 2
     * 1-letter drive names are not allowed */
    if ( len < 2u )
    {
      ret = F_ERR_INVALIDNAME;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    if ( a_tmp[len - 1u] == F_DRIVE_SEPARATOR )
    {
      len--;
    }

    a_tmp[len] = 0;
    if ( _f_checknamewc( a_tmp ) )
    {
      ret = F_ERR_INVALIDNAME;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    /* check if name is already used */
    drv = _f_getdrv_by_name( p_fm, a_tmp );
    if ( ( drv >= 0 ) && ( drv != drivenum ) )
    {
      ret = F_ERR_DUPLICATED;
    }
  }

  if ( ret == F_NO_ERROR )
  {
  #if USE_MALLOC
    ret = _f_get_pvol( p_fm, drivenum, &p_vi, 1u );
  #else
    p_vi = &p_filesystem->volumes[drivenum];
    ret = _f_mutex_get( p_fm, p_vi );
  #endif
  }

  if ( ret == F_NO_ERROR )
  {
    psp_memcpy( p_vi->a_volname, a_tmp, ( len + 1u ) * sizeof( ch ) );
  }

  return fn_setlasterror( p_fm, ret );
} /* fn_setvolname */


/****************************************************************************
 *
 * fm_getvolname
 *
 * getting the name of a volume
 *
 * INPUTS
 *
 * p_fm - multi structure pointer
 * drivenum - volume number
 * buffer - where to store name of the volume
 * maxlen - buffer length (possible size is F_MAXPATHNAME)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
  #if HCC_UNICODE
int fn_wgetvolname ( F_MULTI * p_fm, int drivenum, wchar * p_buffer, int maxlen );
  #endif

int fn_getvolname ( F_MULTI * p_fm, int drivenum, char * p_buffer, int maxlen )
{
  #if HCC_UNICODE
  wchar  a_tmp[FN_MAXPATHNAME];
  int    ret;

  if ( maxlen > FN_MAXPATHNAME )
  {
    maxlen = FN_MAXPATHNAME;
  }

  ret = fn_wgetvolname( p_fm, drivenum, a_tmp, maxlen );
  (void)_fromwchar( p_buffer, a_tmp );
  return ret;
}

int fn_wgetvolname ( F_MULTI * p_fm, int drivenum, wchar * p_buffer, int maxlen )
{
  #endif /* HCC_UNICODE */
  F_VOLUME * p_vi;
  uint32_t   i;
  int        ret;
  W_CHAR     ch;

  ret = F_NO_ERROR;
  p_vi = NULL;

  if ( ( drivenum < 0 ) || ( drivenum >= FN_MAXVOLUME ) )
  {
    ret = F_ERR_INVALIDDRIVE;
  }

  if ( ret == F_NO_ERROR )
  {
  #if USE_MALLOC
    ret = _f_get_pvol( p_fm, drivenum, &p_vi, 1u );
  #else
    p_vi = &p_filesystem->volumes[drivenum];
    ret = _f_mutex_get( p_fm, p_vi );
  #endif
  }

  if ( ( ret == F_NO_ERROR ) && ( maxlen > 0 ) )
  {
    maxlen--;               /* needed for termination */

    for ( i = 0 ; i < (uint32_t)maxlen ; i++ )
    {
      ch = p_vi->a_volname[i];
      p_buffer[i] = ch;
      if ( !ch )
      {
        break;
      }
    }

    p_buffer[i] = 0;        /* terminate string */
  }

  return fn_setlasterror( p_fm, ret );
} /* fn_getvolname */

 #endif /* F_VOLNAME_SUPPORT */


/****************************************************************************
 *
 * fn_getdcwd
 *
 * getting a drive current working directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - drive number of which drive current folder needed
 * buffer - where to store current working folder
 * maxlen - buffer length (possible size is FN_MAXPATHNAME)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_getdcwd ( F_MULTI * fm, int drivenum, char * buffer, int maxlen )
{
 #if HCC_UNICODE
  wchar  cwd[FN_MAXPATHNAME];
  int    ret;

  ret = fn_wgetdcwd( fm, drivenum, cwd, maxlen );
  if ( ret == F_NO_ERROR )
  {
    (void)_fromwchar( buffer, cwd );
  }

  return ret;
} /* fn_getcwd */


int fn_wgetdcwd ( F_MULTI * fm, int drivenum, wchar * buffer, int maxlen )
{
 #endif /* HCC_UNICODE */
  F_VOLUME     * vi;
  int            a;
  W_CHAR       * cwd;
  int            ret;
 #if USE_TASK_SEPARATED_CWD && USE_MALLOC
  F_MULTI_VOLS * p_vols;
 #endif
  W_CHAR         ch;

  if ( ( drivenum < 0 ) || ( drivenum >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

 #if USE_MALLOC

  ret = _f_get_pvol( fm, drivenum, &vi, 1u );

 #else /* #if USE_MALLOC */

  vi = &p_filesystem->volumes[drivenum];
  ret = _f_mutex_get( fm, vi );

 #endif /* #if USE_MALLOC */

  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if USE_TASK_SEPARATED_CWD
  #if USE_MALLOC
  p_vols = fm->f_vols;
  cwd = NULL;
  while ( p_vols != NULL )
  {
    if ( p_vols->drivenum == drivenum )
    {
      cwd = p_vols->cwd;
      break;
    }

    p_vols = p_vols->p_next;
  }

  if ( cwd == NULL )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  #else /* if USE_MALLOC */
  cwd = fm->f_vols[drivenum].cwd;
  #endif /* #elif USE_MALLOC */
 #else /* if USE_TASK_SEPARATED_CWD */
  cwd = vi->cwd;
 #endif /* elif #if USE_TASK_SEPARATED_CWD */

  if ( _f_checkstatus( vi, 0 ) )
  {
 #if USE_TASK_SEPARATED_CWD
  #if USE_MALLOC
    if ( p_vols != NULL )
    {
      p_vols->cwd[0] = 0;                  /* remove cwd */
    }

  #else
    fm->f_vols[drivenum].cwd[0] = 0;       /* remove cwd */
  #endif
 #else
    vi->cwd[0] = 0;
 #endif
    vi->state = F_STATE_NEEDMOUNT;   /* mount is needed */
  }

  if ( !maxlen )
  {
    return fn_setlasterror( fm, F_NO_ERROR );
  }

  maxlen--;     /* need for termination */
  if ( maxlen )
  {
    *buffer++ = F_PATH_SEPARATOR;
    maxlen--;
  }


  for ( a = 0 ; a < maxlen ; a++ )
  {
    ch = (W_CHAR)cwd[a];
    buffer[a] = ch;
    if ( !ch )
    {
      break;
    }
  }

  buffer[a] = 0;      /* add terminator at the end */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wgetdcwd */


/****************************************************************************
 *
 * fn_getcwd
 *
 * getting a current working directory of current drive
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * buffer - where to store current working folder
 * maxlen - buffer length (possible size is FN_MAXPATHNAME)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_getcwd ( F_MULTI * fm, char * buffer, int maxlen )
{
 #if HCC_UNICODE
  wchar  cwd[FN_MAXPATHNAME];
  int    ret;

  ret = fn_wgetcwd( fm, cwd, maxlen );
  if ( ret == F_NO_ERROR )
  {
    (void)_fromwchar( buffer, cwd );
  }

  return ret;
} /* fn_getcwd */


int fn_wgetcwd ( F_MULTI * fm, wchar * buffer, int maxlen )
{
 #endif /* HCC_UNICODE */
  F_VOLUME     * vi;
  int            a;
  W_CHAR       * cwd;
  int            ret;
  int            drivenum;
 #if USE_TASK_SEPARATED_CWD && USE_MALLOC
  F_MULTI_VOLS * p_vols;
 #endif
  W_CHAR         ch;

  drivenum = fn_getdrive( fm );
  if ( ( drivenum < 0 ) || ( drivenum >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

 #if USE_MALLOC

  ret = _f_get_pvol( fm, drivenum, &vi, 1u );

 #else /* #if USE_MALLOC */

  vi = &p_filesystem->volumes[drivenum];
  ret = _f_mutex_get( fm, vi );

 #endif /* #if USE_MALLOC */

  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if USE_TASK_SEPARATED_CWD
  #if USE_MALLOC
  p_vols = fm->f_vols;
  cwd = NULL;
  while ( p_vols != NULL )
  {
    if ( p_vols->drivenum == drivenum )
    {
      cwd = p_vols->cwd;
      break;
    }

    p_vols = p_vols->p_next;
  }

  if ( cwd == NULL )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  #else /* if USE_MALLOC */
  cwd = fm->f_vols[drivenum].cwd;
  #endif /* #elif USE_MALLOC */
 #else /* if USE_TASK_SEPARATED_CWD */
  cwd = vi->cwd;
 #endif /* elif #if USE_TASK_SEPARATED_CWD */

  if ( _f_checkstatus( vi, 0 ) )
  {
 #if USE_TASK_SEPARATED_CWD
  #if USE_MALLOC
    if ( p_vols != NULL )
    {
      p_vols->cwd[0] = 0;                  /* remove cwd */
    }

  #else
    fm->f_vols[drivenum].cwd[0] = 0;       /* remove cwd */
  #endif
 #else
    vi->cwd[0] = 0;
 #endif
    vi->state = F_STATE_NEEDMOUNT;   /* mount is needed */
  }

  if ( !maxlen )
  {
    return fn_setlasterror( fm, F_NO_ERROR );
  }

  maxlen--;     /* need for termination */
  if ( maxlen )
  {
    *buffer++ = F_PATH_SEPARATOR;
    maxlen--;
  }

  for ( a = 0 ; a < maxlen ; a++ )
  {
    ch = cwd[a];
    buffer[a] = ch;
    if ( !ch )
    {
      break;
    }
  }

  buffer[a] = 0;      /* add terminator at the end */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wgetcwd */


/****************************************************************************
 *
 * fn_findfirst
 *
 * find a file(s) or directory(s) in directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - filename (with or without wildcards)
 * find - where to store found file information
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_findfirst ( F_MULTI * fm, const char * filename, FN_FIND * find )
{
 #if HCC_UNICODE
  wchar     s[FN_MAXPATHNAME];
  FN_WFIND  find2;
  int       rc;

  rc = fn_wfindfirst( fm, _towchar( s, filename ), &find2 );
  if ( rc == F_NO_ERROR )
  {
    int  i;
    (void)_fromwchar( find->filename, find2.filename );
    for ( i = 0 ; i < F_MAXSNAME ; i++ )
    {
      find->name[i] = find2.name[i];
    }

    for ( i = 0 ; i < F_MAXSEXT ; i++ )
    {
      find->ext[i] = find2.ext[i];
    }

    find->attr = find2.attr;
    find->ctime = find2.ctime;
    find->cdate = find2.cdate;
    find->cluster = find2.cluster;
    find->filesize = find2.filesize;
    find->findfsname = find2.findfsname;
    find->pos = find2.pos;
  }

  return fn_setlasterror( fm, rc );
} /* fn_findfirst */

int fn_wfindfirst ( F_MULTI * fm, const wchar * filename, FN_WFIND * find )
{
 #endif /* if HCC_UNICODE */
  F_VOLUME * vi;
  int        ret;

  if ( _f_setfsname( fm, filename, &find->findfsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                /* invalid name */
  }

  if ( _f_checkname( find->findfsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                        /* invalid name, wildcard is ok */
  }

  ret = _f_getvolume( fm, find->findfsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( !_f_findpath( vi, &find->findfsname, &find->pos ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );                                                  /* search for path */
  }

 #if HCC_UNICODE
  ret = fn_wfindnext( fm, find );
 #else
  ret = fn_findnext( fm, find );
 #endif
  return fn_setlasterror( fm, ret );
} /* fn_wfindfirst */


/****************************************************************************
 *
 * fn_findnext
 *
 * find further file(s) or directory(s) in directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * find - where to store found file information (findfirst should call 1st)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_findnext ( F_MULTI * fm, FN_FIND * find )
{
 #if HCC_UNICODE
  FN_WFIND  find2;
  int       rc;

  find2.findfsname = find->findfsname;
  find2.pos = find->pos;
  rc = fn_wfindnext( fm, &find2 );
  if ( rc == F_NO_ERROR )
  {
    int  i;
    (void)_fromwchar( find->filename, find2.filename );
    for ( i = 0 ; i < F_MAXSNAME ; i++ )
    {
      find->name[i] = find2.name[i];
    }

    for ( i = 0 ; i < F_MAXSEXT ; i++ )
    {
      find->ext[i] = find2.ext[i];
    }

    find->attr = find2.attr;
    find->ctime = find2.ctime;
    find->cdate = find2.cdate;
    find->cluster = find2.cluster;
    find->filesize = find2.filesize;
    find->findfsname = find2.findfsname;
    find->pos = find2.pos;
  }

  return fn_setlasterror( fm, rc );
} /* fn_findnext */

int fn_wfindnext ( F_MULTI * fm, FN_WFIND * find )
{
 #endif /* if HCC_UNICODE */
  F_LFNINT       lfn;
  F_VOLUME     * vi;
  F_DIRENTRY   * de;
  int            a;
  int            ret;
  unsigned long  ofsize;

  ret = _f_getvolume( fm, find->findfsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( !_f_findlfilewc( vi, find->findfsname.lname, &find->pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

 #if (SAFEFAT)
  SAFEVOLUME
  {
    if ( de->attr & F_ATTR_HIDDEN )
    {
      char  safesubdir = 1;

      /* check whether we found safe subdirectory */
      for ( a = 0 ; a < F_MAXSNAME ; a++ )
      {
        if ( de->name[a] != s_subdir[a] )
        {
          safesubdir = 0;
          break;
        }
      }

      /* if this is true go to next entry */
      if ( safesubdir )
      {
        find->pos.pos++;
        if ( !_f_findlfilewc( vi, find->findfsname.lname, &find->pos, &de, &lfn ) )
        {
          return fn_setlasterror( fm, F_ERR_NOTFOUND );
        }
      }
    }
  }
 #endif /* if (SAFEFAT) */

  for ( a = 0 ; a < F_MAXSNAME ; a++ )
  {
    find->name[a] = de->name[a];
  }

  for ( a = 0 ; a < F_MAXSEXT ; a++ )
  {
    find->ext[a] = de->ext[a];
  }

  (void)psp_memcpy( (void *)( find->filename ), lfn.name, sizeof( find->filename ) );

  find->attr = de->attr;
  find->cdate = _f_get16bitl( de->cdate );
  find->ctime = _f_get16bitl( de->ctime );
  find->filesize = _f_get32bitl( de->filesize );
  find->cluster = _f_getdecluster( vi, de );

  if ( _f_findopensize( &ofsize, find->findfsname.drivenum, &find->pos ) )
  {
    find->filesize = ofsize;
  }

  find->pos.pos++;   /* goto next position */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wfindnext */


/****************************************************************************
 *
 * fn_chdir
 *
 * change current working directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * dirname - new working directory name
 *
 * RETURNS
 *
 * 0 - if successfully
 * other - if any error
 *
 ***************************************************************************/
int fn_chdir ( F_MULTI * fm, const char * dirname )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_chdir sets last error */
  return fn_wchdir( fm, _towchar( s, dirname ) );
}

int fn_wchdir ( F_MULTI * fm, const wchar * dirname )
{
 #endif
  F_POS      pos;
  F_VOLUME * vi;
  F_NAME     fsname;
  int        len;
  int        a;
  int        ret;

  ret = _f_setfsname( fm, dirname, &fsname );
  if ( ret == 1 )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );           /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name, wildcard is ok */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  for ( len = 0 ; fsname.path[len] ; len++ )
  {
  }

  if ( len )
  {
    fsname.path[len++] = F_PATH_SEPARATOR;
  }

  for ( a = 0 ; ; )
  {
    W_CHAR  ch = fsname.lname[a++];
    if ( len >= FN_MAXPATHNAME )
    {
      return fn_setlasterror( fm, F_ERR_INVALIDNAME );      /* resulting pathname doesn't fit into fsname.path */
    }

    fsname.path[len++] = ch;
    if ( !ch )
    {
      break;
    }
  }

  if ( !( _f_findpath( vi, &fsname, &pos ) ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  for ( a = 0 ; a < FN_MAXPATHNAME ; a++ )
  {
    vi->cwd[a] = fsname.path[a];
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wchdir */


/****************************************************************************
 *
 * _f_createlfn
 *
 * Create a raw lfn entry and short name,extension from long filename
 *
 * INPUTS
 *
 * lname - original long file name
 * lfn - lfn structure where to create raw lfn entry
 * name - where to create 8 bytes short name
 * ext - where to create 3 bytes short extension
 *
 ***************************************************************************/
static void _f_createlfn ( W_CHAR * lname, F_LFNINT * lfn, char * name, char * ext )
{
 #if HCC_UNICODE
  uint32_t  left;
 #endif
  int       len;
  int       a, b;
  int       dotsfromstart = 0;
  int       extdot = -1;

  lfn->state = F_LFNSTATE_INV;

  /* calculate the length of the filename */
  for ( len = 0 ; ; len++ )
  {
    if ( !lname[len] )
    {
      break;
    }
  }

  lfn->end = (unsigned long)len;

  (void)psp_memset( name, ' ', 8 );
  (void)psp_memset( ext, ' ', 3 );

  /* check if it starts with '.' e.g. ".foo" */
  if ( lname[0] == '.' )
  {
    /* calculates the starting dots */
    for ( a = 0 ; a < len ; a++ )
    {
      if ( lname[a] != '.' )
      {
        break;
      }

      dotsfromstart++;
    }
  }

  /* generating extension */
  for ( a = len ; a > 0 ; a-- )
  {
    if ( lname[a - 1] == '.' )
    {
      /* check if we reach the starting dots, in this case this is not an extension */
      if ( a == dotsfromstart )
      {
        break;
      }

      extdot = a - 1;

      for ( b = 0 ; ; a++ )
      {
        W_CHAR  ch = (W_CHAR)_f_toupper( lname[a] );
        if ( !ch )
        {
          break;
        }

        if ( ch == 32 )
        {
          continue;
        }

        if ( ch == ']' )
        {
          ch = '_';
        }

        if ( ch == '[' )
        {
          ch = '_';
        }

 #if HCC_UNICODE
        if ( f_unicode_to_ascii != NULL )
        {
          left = (unsigned long)( 3 - b );
          if ( !f_unicode_to_ascii( &ext[b], ch, &left ) )
          {
            b += left;
          }
          else
          {
            ext[b++] = (char)ch;        /* conversion failed -> we do the truncation */
          }
        }
        else
        {
          ext[b++] = (char)ch;          /* no conversion routine -> we do the truncation */
        }

 #else  /* if HCC_UNICODE */
        ext[b++] = (char)ch;
 #endif /* if HCC_UNICODE */
        if ( b == 3 )
        {
          break;
        }
      }

      break;
    }
  }

  /* generating filename */
  for ( a = b = 0 ; ; a++ )
  {
    W_CHAR  ch = (W_CHAR)_f_toupper( lname[a] );
    if ( !ch )
    {
      break;
    }

    if ( ch == 32 )
    {
      continue;
    }

    if ( ch == '.' )
    {
      /* if we reach extension dot then stop other case skip dots */
      if ( a == extdot )
      {
        break;
      }
      else
      {
        continue;
      }
    }

    if ( ch == ']' )
    {
      ch = '_';
    }

    if ( ch == '[' )
    {
      ch = '_';
    }

 #if HCC_UNICODE
    if ( f_unicode_to_ascii != NULL )
    {
      left = (unsigned long)( 8 - b );
      if ( !f_unicode_to_ascii( &name[b], ch, &left ) )
      {
        b += left;
      }
      else
      {
        name[b++] = (char)ch;           /* conversion failed -> we do the truncation */
      }
    }
    else
    {
      name[b++] = (char)ch;             /* no conversion routine -> we do the truncation */
    }

 #else /* if HCC_UNICODE */
    name[b++] = (char)ch;
 #endif /* if HCC_UNICODE */
    if ( b == 8 )
    {
      break;
    }
  }

 #if F_SHIFT_JIS_SUPPORT
  if ( name[0] == F_DELETED_CHAR )
  {
    name[0] = F_ALT_DELETED_CHAR;
  }

 #endif

  _f_getfilename( (W_CHAR *)lfn->name, name, ext );
  for ( a = 0 ; ; a++ )
  {
    if ( lname[a] != lfn->name[a] )
    {
      for ( a = 7 ; a >= 0 ; a-- )
      {
        if ( name[a] != 32 )
        {
          break;
        }
      }

      if ( a < 0 )
      {
        return;
      }

      a++;       /* goto next char */
      if ( a > 6 )
      {
        a = 6;
      }

      lfn->start = (unsigned long)a;     /* start counter of name */

      lfn->state = F_LFNSTATE_LFN;
      lfn->ord = (unsigned char)( ( len + 12 ) / 13 );
      return;
    }

    if ( !lfn->name[a] )
    {
      break;
    }
  }

  /* sfn and lfn are th same */
  lfn->state = F_LFNSTATE_SFN;
  lfn->ord = 0; /* no lfn needed */
} /* _f_createlfn */


/****************************************************************************
 *
 * _f_geterasedcluster
 *
 * allocate and erasing a cluster
 *
 * INPUTS
 *
 * vi - volumeinfo
 * pcluster - pointer to a cluster variable where to store allocated value
 *
 * RETURNS
 *
 * error code
 *
 ***************************************************************************/
static int _f_geterasedcluster ( F_VOLUME * vi, unsigned long * pcluster )
{
  /* erase whole sector buffer */
  (void)psp_memset( vi->sectorbuffer, 0, ( vi->bootrecord.bytes_per_sector ) ); /* set zeroes to write */

  for ( ; ; )
  {
    int            ret;
    unsigned long  cluster;

    ret = _f_alloccluster( vi, &cluster );  /* get a new one */
    if ( ret )
    {
      return ret;
    }

    if ( cluster < F_CLUSTER_RESERVED )
    {
      F_POS  pos;
      char   error = 0;

      _f_clustertopos( vi, cluster, &pos );

      while ( pos.sector < pos.sectorend )
      {
        ret = _f_writesector( vi, vi->sectorbuffer, pos.sector, 1 );
        if ( ret )
        {
          if ( vi->state != F_STATE_WORKING )
          {
            return ret;
          }

 #if NONSAFEFAT
          NONSAFEVOLUME
          {
            ret = _f_setclustervalue( vi, cluster, F_CLUSTER_BAD );
          }
 #endif

 #if SAFEFAT
          SAFEVOLUME
          {
            ret = safe_setcluster( vi, cluster, F_CLUSTER_BAD );
          }
 #endif
          if ( ret )
          {
            return ret;
          }

          error = 1;
          break;
        }

        pos.sector++;
      }

      if ( !error )
      {
        *pcluster = cluster;
        return F_NO_ERROR;
      }
    }
    else
    {
      /* there is no more cluster available */
      return F_ERR_NOMOREENTRY;
    }
  }
} /* _f_geterasedcluster */


/****************************************************************************
 *
 * _f_is_upper_sfn
 *
 * Returns 0 if upper case version of pw_lname isn't equal to the
 * short filename given in pc_name and pc_ext
 *
 *
 ***************************************************************************/
static uint32_t _f_is_upper_sfn ( W_CHAR * pw_lname, char * pc_name, char * pc_ext )
{
  uint32_t  i, equals;

  i = 0u;
  equals = 1u;

  /* 1st we compare *pw_lname with *pc_name until the 1st space in *pc_name */
  while ( ( i < F_MAXSNAME ) && ( pc_name[i] != ' ' ) )
  {
    if ( pc_name[i++] != (char)( _f_toupper( *pw_lname ) ) )
    {
      equals = 0u;
      break;
    }

    pw_lname++;
  }

  if ( equals )
  {
    /* either *pw_lname ends here or it continues with a '.' */
    if ( ( *pw_lname != '.' ) && ( pc_ext[0] != ' ' ) )
    {
      equals = 0u;
    }
    else
    {
      pw_lname++;
    }
  }

  if ( equals )
  {
    /* now we compare *pw_lname and *pc_ext */
    i = 0u;
    while ( ( i < F_MAXSEXT ) && ( pc_ext[i] != ' ' ) )
    {
      if ( pc_ext[i++] != (char)( _f_toupper( *pw_lname ) ) )
      {
        equals = 0u;
        break;
      }

      pw_lname++;
    }
  }

  if ( *pw_lname )
  {
    /* if *pw_lname has more characters then it differs from the short filename */
    equals = 0u;
  }

  return equals;
} /* _f_is_upper_sfn */


 #if F_SHIFT_JIS_SUPPORT


/****************************************************************************
 *
 * _truncate_name
 *
 * Truncates *p_name at p_lfn->start but doesn't cut valid SHIFT JIS characters
 *
 ***************************************************************************/
static void _truncate_name ( F_LFNINT * p_lfn, uint8_t a_name[8] )
{
  uint32_t  idx;
  uint32_t  shjis_1st;

  if ( p_lfn->start > 0u )
  {
    shjis_1st = 0u;
    for ( idx = 0u ; idx < p_lfn->start ; idx++ )
    {
      if ( !shjis_1st )
      {
        if ( shjis_valid_1st( a_name[idx] ) )
        {
          shjis_1st = 1u;
        }
      }
      else
      {
        shjis_1st = 0u;
      }
    }

    if ( shjis_1st != 0u )
    {
      /* p_lfn->start cuts a SHIFT_JIS character */
      p_lfn->start -= 1u;
      for ( idx = p_lfn->start ; idx < 8u ; idx++ )
      {
        a_name[idx] = ' ';
      }
    }
  }
} /* _truncate_name */

 #endif /* F_SHIFT_JIS_SUPPORT */


/****************************************************************************
 *
 * _f_addentry
 *
 * Add a new directory entry into driectory list
 *
 * INPUTS
 *
 * vi - volumeinfo
 * fsname - filled F_NAME structure
 * pos - where directory cluster chains starts
 * pde - F_DIRENTRY pointer where to store the entry where it was added
 *
 * RETURNS
 *
 * 0 - if successfully added
 * other - if any error (see FS_xxx errorcodes)
 *
 ***************************************************************************/
static int _f_addentry ( F_VOLUME * vi, F_NAME * fsname, F_POS * pos, F_DIRENTRY * * pde )
{
  char           name[8];
  char           ext[3];
  F_LFNINT       lfn;
  int            ret;
  FN_FILEINT   * file;
  long           num = 0;
  long           len = 0;
  long           start = -1;
  unsigned long  cluster;
  F_DIRENTRY     de;

 #if (SAFEFAT)
  int  postmpdirchain = 0;
 #endif

  if ( !fsname->lname[0] )
  {
    return F_ERR_INVALIDNAME;
  }

  if ( isonlydotordoubledots( fsname->lname ) )
  {
    return F_ERR_INVALIDNAME;
  }

  if ( isonlydotsandspaces( fsname->lname ) )
  {
    return F_ERR_INVALIDNAME;
  }

  _f_createlfn( fsname->lname, &lfn, name, ext );

  if ( lfn.state == F_LFNSTATE_INV )
  {
    return F_ERR_INVALIDNAME;
  }

  file = _f_opendir( vi, fsname->drivenum, pos->cluster );
  if ( !file )
  {
    return F_ERR_NOMOREENTRY;
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return _f_closedir( vi, file, ret );
    }
  }
 #endif

  for ( ; ; )
  {
    ret = _f_readdir( vi, &de, file );
    if ( ret == F_ERR_EOF )
    {
      cluster = 0u;

      if ( ( !file->pos.cluster ) || ( file->pos.cluster >= F_CLUSTER_RESERVED ) )
      {
        return _f_closedir( vi, file, F_ERR_NOMOREENTRY );    /* EOF!! root FAT16,FAT12; */
      }

      /* allocate and erasing a new cluster */
      ret = _f_geterasedcluster( vi, &cluster );
      if ( ret )
      {
        return _f_closedir( vi, file, ret );
      }

      if ( cluster < F_CLUSTER_RESERVED )
      {
 #if NONSAFEFAT
        NONSAFEVOLUME
        {
          ret = _f_setclustervalue( vi, cluster, F_CLUSTER_LAST );
        }
 #endif

 #if SAFEFAT
        SAFEVOLUME
        {
          ret = safe_setcluster( vi, cluster, F_CLUSTER_LAST );
        }
 #endif

        if ( ret )
        {
          return _f_closedir( vi, file, ret );
        }

 #if NONSAFEFAT
        NONSAFEVOLUME
        {
          ret = _f_setclustervalue( vi, file->pos.cluster, cluster );
        }
 #endif

 #if SAFEFAT
        SAFEVOLUME
        {
          ret = safe_setcluster( vi, file->pos.cluster, cluster );
        }
 #endif
        if ( ret )
        {
          return _f_closedir( vi, file, ret );
        }

 #if NONSAFEFAT
        NONSAFEVOLUME
        {
          ret = _f_writefatsector( vi );
          if ( ret )
          {
            return _f_closedir( vi, file, ret );
          }
        }
 #endif
      }
      else
      {
        return _f_closedir( vi, file, F_ERR_NOMOREENTRY );
      }

 #if SAFEFAT
      SAFEVOLUME
      {
        /* setting up temp dir chain for seekdir and nextdirsector*/
        if ( postmpdirchain < F_MAX_TMPDIRCHAIN - 3 )
        {
          vi->safe.tmpdirchain[postmpdirchain] = file->pos.cluster;
          vi->safe.tmpdirchain[postmpdirchain + 1] = cluster;
          vi->safe.tmpdirchain[postmpdirchain + 2] = 0;
          postmpdirchain++;
        }
        else
        {
          return _f_closedir( vi, file, F_ERR_NOMOREENTRY );
        }
      }
 #endif

      /* read newly crated cluster's data (all zeroes) */
      ret = _f_readdir( vi, &de, file ); /* read new entry */
    }

    if ( ret )
    {
      return _f_closedir( vi, file, ret );
    }

    /* searching continuesly free entries */
    if ( ( !de.name[0] ) || ( de.name[0] == F_DELETED_CHAR ) )
    {
      if ( start == -1 )
      {
        start = num;
        len = 0;
      }

      len++;

      /* check if fit into this area */
      if ( len - 1 == lfn.ord )
      {
        if ( lfn.state == F_LFNSTATE_SFN )
        {
          ret = _f_seekdir( vi, file, start, FN_SEEK_SET );
          if ( ret )
          {
            return _f_closedir( vi, file, ret );
          }

          _f_initentry( &de, name, ext );

          if ( vi->mediatype == F_FAT32_MEDIA )
          {
            uint16_t  time, date;
            _f_getcurrenttimedate( &time, &date );
            _f_set16bitl( de.crtdate, date );           /* if there is realtime clock then creation date could be set from */
            _f_set16bitl( de.crttime, time );           /* if there is realtime clock then creation time could be set from */
            _f_set16bitl( de.lastaccessdate, date );    /* if there is realtime clock then creation date could be set from */
          }

          ret = _f_writedir( vi, &de, file );
          if ( ret )
          {
            return _f_closedir( vi, file, ret );
          }
        }
        else
        {
          long           a;
          int            b;
          unsigned char  ok;
          F_LFN        * plfn = (F_LFN *)( &de );

          /* searching a proper new SFN name */
          {
            unsigned char * pbitp;
            long            range;

            if ( _f_is_upper_sfn( fsname->lname, name, ext ) )
            {
              /* At this point we're safe to advance to 'nameok' because preceding
               * _f_find_file() calls ruled out the presence of the upper case
               * version of fsname->lname */
              goto nameok;
            }

            pbitp = vi->pbitp;
            range = 0u;
            (void)psp_memset( pbitp, 0, 64 ); /* reset all bits*/
            pbitp[0] = 1;                     /* ~0 is not allowed */

            for ( ; ; )
            {
              ret = _f_seekdir( vi, file, 0, FN_SEEK_SET );
              if ( ret )
              {
                return _f_closedir( vi, file, ret );
              }

              /* compare 8+3 file name*/
              for ( ; ; )
              {
                ok = 1;
                ret = _f_readdir( vi, &de, file );
                if ( ret == F_ERR_EOF )
                {
                  break;
                }

                if ( ret )
                {
                  return _f_closedir( vi, file, ret );
                }

                if ( !de.name[0] )
                {
                  break;
                }

                if ( de.name[0] == F_DELETED_CHAR )
                {
                  continue;
                }

                if ( de.attr == F_ATTR_LFN )
                {
                  continue;
                }

                /* 1st we compare the extension */
                for ( b = 0 ; b < 3 ; b++ )
                {
                  if ( de.ext[b] != ext[b] )
                  {
                    ok = 0;
                    break;
                  }
                }

                if ( ok )
                {
                  for ( b = 0 ; b < 8 ; b++ )
                  {
                    if ( de.name[b] != name[b] )
                    {
                      if ( de.name[b] == '~' )
                      {
                        long  num3 = 0;
                        for ( b++ ; b < 8 ; b++ )
                        {
                          if ( ( de.name[b] >= '0' ) && ( de.name[b] <= '9' ) )
                          {
                            num3 *= 10;
                            num3 += (long)( de.name[b] ) - '0';
                          }
                          else
                          {
                            if ( de.name[b] != 0x20 )
                            {
                              ok = 0;
                            }

                            break;
                          }
                        }

                        if ( ok )
                        {
                          num3 -= range;
                          if ( ( num3 >= 0 ) && ( num3 < 512 ) )
                          {
                            pbitp[num3 >> 3] |= 1 << ( num3 & 7 );
                          }
                        }
                      }

                      break;
                    }
                  }
                }
              }

              for ( a = 0 ; a < 512 ; a++ )
              {
                if ( pbitp[a >> 3] & ( 1 << ( a & 7 ) ) )
                {
                  continue;
                }

                a += range;
                if ( a < 10 )
                {
                  if ( lfn.start > 6 )
                  {
                    lfn.start = 6;
                  }

 #if F_SHIFT_JIS_SUPPORT
                  _truncate_name( &lfn, (uint8_t *)name );
 #endif
                  name[lfn.start] = '~';
                  name[lfn.start + 1] = (char)( ( a % 10 ) + '0' );
                }
                else if ( a < 100 )
                {
                  if ( lfn.start > 5 )
                  {
                    lfn.start = 5;
                  }

 #if F_SHIFT_JIS_SUPPORT
                  _truncate_name( &lfn, (uint8_t *)name );
 #endif
                  name[lfn.start] = '~';
                  name[lfn.start + 1] = (char)( ( a / 10 ) + '0' );
                  name[lfn.start + 2] = (char)( ( a % 10 ) + '0' );
                }
                else if ( a < 1000 )
                {
                  if ( lfn.start > 4 )
                  {
                    lfn.start = 4;
                  }

 #if F_SHIFT_JIS_SUPPORT
                  _truncate_name( &lfn, (uint8_t *)name );
 #endif
                  name[lfn.start] = '~';
                  name[lfn.start + 1] = (char)( ( a / 100 ) + '0' );
                  a %= 100;
                  name[lfn.start + 2] = (char)( ( a / 10 ) + '0' );
                  name[lfn.start + 3] = (char)( ( a % 10 ) + '0' );
                }
                else if ( a < 10000 )
                {
                  if ( lfn.start > 3 )
                  {
                    lfn.start = 3;
                  }

 #if F_SHIFT_JIS_SUPPORT
                  _truncate_name( &lfn, (uint8_t *)name );
 #endif
                  name[lfn.start] = '~';
                  name[lfn.start + 1] = (char)( ( a / 1000 ) + '0' );
                  a %= 1000;
                  name[lfn.start + 2] = (char)( ( a / 100 ) + '0' );
                  a %= 100;
                  name[lfn.start + 3] = (char)( ( a / 10 ) + '0' );
                  name[lfn.start + 4] = (char)( ( a % 10 ) + '0' );
                }
                else
                {
                  return _f_closedir( vi, file, F_ERR_NOMOREENTRY );
                }

                goto nameok;
              }

              range += 512;
              (void)psp_memset( pbitp, 0, 64 );            /* reset all bits*/
            }
          }
nameok:

          /* seek back to LFN start */
          ret = _f_seekdir( vi, file, start, FN_SEEK_SET );
          if ( ret )
          {
            return _f_closedir( vi, file, ret );
          }

          /* calculate LFN checksum */
          {
            unsigned char  chksum = 0;

            for ( a = 0 ; a < 8 ; a++ )
            {
              chksum = (unsigned char)( ( ( ( chksum & 1 ) << 7 ) | ( ( chksum & 0xfe ) >> 1 ) ) + name[a] );
            }

            for ( a = 0 ; a < 3 ; a++ )
            {
              chksum = (unsigned char)( ( ( ( chksum & 1 ) << 7 ) | ( ( chksum & 0xfe ) >> 1 ) ) + ext[a] );
            }

            lfn.chksum = chksum;
          }

          /* write LFN entries */
          for ( b = 1, a = lfn.ord ; a > 0 ; a-- )
          {
            unsigned long  npos = (unsigned long)( ( a - 1 ) * 13 );
            (void)psp_memset( plfn, 0, sizeof( F_LFN ) );

            if ( b == 1 )
            {
              plfn->ord = (unsigned char)( a + 0x40 );
            }
            else
            {
              plfn->ord = (unsigned char)a;
            }

            b = 0;

            plfn->chksum = lfn.chksum;

 #if HCC_UNICODE
            if ( npos + 0 <= lfn.end )
            {
              plfn->lfn_1 = (unsigned char)fsname->lname[npos + 0];
              plfn->lfnhi_1 = (unsigned char)( fsname->lname[npos + 0] >> 8 );
            }
            else
            {
              plfn->lfn_1 = plfn->lfnhi_1 = (unsigned char)255;
            }

            if ( npos + 1 <= lfn.end )
            {
              plfn->lfn_2 = (unsigned char)fsname->lname[npos + 1];
              plfn->lfnhi_2 = (unsigned char)( fsname->lname[npos + 1] >> 8 );
            }
            else
            {
              plfn->lfn_2 = plfn->lfnhi_2 = (unsigned char)255;
            }

            if ( npos + 2 <= lfn.end )
            {
              plfn->lfn_3 = (unsigned char)fsname->lname[npos + 2];
              plfn->lfnhi_3 = (unsigned char)( fsname->lname[npos + 2] >> 8 );
            }
            else
            {
              plfn->lfn_3 = plfn->lfnhi_3 = (unsigned char)255;
            }

            if ( npos + 3 <= lfn.end )
            {
              plfn->lfn_4 = (unsigned char)fsname->lname[npos + 3];
              plfn->lfnhi_4 = (unsigned char)( fsname->lname[npos + 3] >> 8 );
            }
            else
            {
              plfn->lfn_4 = plfn->lfnhi_4 = (unsigned char)255;
            }

            if ( npos + 4 <= lfn.end )
            {
              plfn->lfn_5 = (unsigned char)fsname->lname[npos + 4];
              plfn->lfnhi_5 = (unsigned char)( fsname->lname[npos + 4] >> 8 );
            }
            else
            {
              plfn->lfn_5 = plfn->lfnhi_5 = (unsigned char)255;
            }

            if ( npos + 5 <= lfn.end )
            {
              plfn->lfn_6 = (unsigned char)fsname->lname[npos + 5];
              plfn->lfnhi_6 = (unsigned char)( fsname->lname[npos + 5] >> 8 );
            }
            else
            {
              plfn->lfn_6 = plfn->lfnhi_6 = (unsigned char)255;
            }

            if ( npos + 6 <= lfn.end )
            {
              plfn->lfn_7 = (unsigned char)fsname->lname[npos + 6];
              plfn->lfnhi_7 = (unsigned char)( fsname->lname[npos + 6] >> 8 );
            }
            else
            {
              plfn->lfn_7 = plfn->lfnhi_7 = (unsigned char)255;
            }

            if ( npos + 7 <= lfn.end )
            {
              plfn->lfn_8 = (unsigned char)fsname->lname[npos + 7];
              plfn->lfnhi_8 = (unsigned char)( fsname->lname[npos + 7] >> 8 );
            }
            else
            {
              plfn->lfn_8 = plfn->lfnhi_8 = (unsigned char)255;
            }

            if ( npos + 8 <= lfn.end )
            {
              plfn->lfn_9 = (unsigned char)fsname->lname[npos + 8];
              plfn->lfnhi_9 = (unsigned char)( fsname->lname[npos + 8] >> 8 );
            }
            else
            {
              plfn->lfn_9 = plfn->lfnhi_9 = (unsigned char)255;
            }

            if ( npos + 9 <= lfn.end )
            {
              plfn->lfn_10 = (unsigned char)fsname->lname[npos + 9];
              plfn->lfnhi_10 = (unsigned char)( fsname->lname[npos + 9] >> 8 );
            }
            else
            {
              plfn->lfn_10 = plfn->lfnhi_10 = (unsigned char)255;
            }

            if ( npos + 10 <= lfn.end )
            {
              plfn->lfn_11 = (unsigned char)fsname->lname[npos + 10];
              plfn->lfnhi_11 = (unsigned char)( fsname->lname[npos + 10] >> 8 );
            }
            else
            {
              plfn->lfn_11 = plfn->lfnhi_11 = (unsigned char)255;
            }

            if ( npos + 11 <= lfn.end )
            {
              plfn->lfn_12 = (unsigned char)fsname->lname[npos + 11];
              plfn->lfnhi_12 = (unsigned char)( fsname->lname[npos + 11] >> 8 );
            }
            else
            {
              plfn->lfn_12 = plfn->lfnhi_12 = (unsigned char)255;
            }

            if ( npos + 12 <= lfn.end )
            {
              plfn->lfn_13 = (unsigned char)fsname->lname[npos + 12];
              plfn->lfnhi_13 = (unsigned char)( fsname->lname[npos + 12] >> 8 );
            }
            else
            {
              plfn->lfn_13 = plfn->lfnhi_13 = (unsigned char)255;
            }

 #else      /* if HCC_UNICODE */
            if ( npos + 0 <= lfn.end )
            {
              plfn->lfn_1 = (unsigned char)fsname->lname[npos + 0];
            }
            else
            {
              plfn->lfn_1 = plfn->lfnhi_1 = (unsigned char)255;
            }

            if ( npos + 1 <= lfn.end )
            {
              plfn->lfn_2 = (unsigned char)fsname->lname[npos + 1];
            }
            else
            {
              plfn->lfn_2 = plfn->lfnhi_2 = (unsigned char)255;
            }

            if ( npos + 2 <= lfn.end )
            {
              plfn->lfn_3 = (unsigned char)fsname->lname[npos + 2];
            }
            else
            {
              plfn->lfn_3 = plfn->lfnhi_3 = (unsigned char)255;
            }

            if ( npos + 3 <= lfn.end )
            {
              plfn->lfn_4 = (unsigned char)fsname->lname[npos + 3];
            }
            else
            {
              plfn->lfn_4 = plfn->lfnhi_4 = (unsigned char)255;
            }

            if ( npos + 4 <= lfn.end )
            {
              plfn->lfn_5 = (unsigned char)fsname->lname[npos + 4];
            }
            else
            {
              plfn->lfn_5 = plfn->lfnhi_5 = (unsigned char)255;
            }

            if ( npos + 5 <= lfn.end )
            {
              plfn->lfn_6 = (unsigned char)fsname->lname[npos + 5];
            }
            else
            {
              plfn->lfn_6 = plfn->lfnhi_6 = (unsigned char)255;
            }

            if ( npos + 6 <= lfn.end )
            {
              plfn->lfn_7 = (unsigned char)fsname->lname[npos + 6];
            }
            else
            {
              plfn->lfn_7 = plfn->lfnhi_7 = (unsigned char)255;
            }

            if ( npos + 7 <= lfn.end )
            {
              plfn->lfn_8 = (unsigned char)fsname->lname[npos + 7];
            }
            else
            {
              plfn->lfn_8 = plfn->lfnhi_8 = (unsigned char)255;
            }

            if ( npos + 8 <= lfn.end )
            {
              plfn->lfn_9 = (unsigned char)fsname->lname[npos + 8];
            }
            else
            {
              plfn->lfn_9 = plfn->lfnhi_9 = (unsigned char)255;
            }

            if ( npos + 9 <= lfn.end )
            {
              plfn->lfn_10 = (unsigned char)fsname->lname[npos + 9];
            }
            else
            {
              plfn->lfn_10 = plfn->lfnhi_10 = (unsigned char)255;
            }

            if ( npos + 10 <= lfn.end )
            {
              plfn->lfn_11 = (unsigned char)fsname->lname[npos + 10];
            }
            else
            {
              plfn->lfn_11 = plfn->lfnhi_11 = (unsigned char)255;
            }

            if ( npos + 11 <= lfn.end )
            {
              plfn->lfn_12 = (unsigned char)fsname->lname[npos + 11];
            }
            else
            {
              plfn->lfn_12 = plfn->lfnhi_12 = (unsigned char)255;
            }

            if ( npos + 12 <= lfn.end )
            {
              plfn->lfn_13 = (unsigned char)fsname->lname[npos + 12];
            }
            else
            {
              plfn->lfn_13 = plfn->lfnhi_13 = (unsigned char)255;
            }

 #endif     /* if HCC_UNICODE */
            plfn->attr = F_ATTR_LFN;

            ret = _f_writedir( vi, &de, file );
            if ( ret )
            {
              return _f_closedir( vi, file, ret );
            }
          }

          /* last entry in LFN is short file name */
          _f_initentry( &de, name, ext );

          {
            uint16_t  time, date;
            _f_getcurrenttimedate( &time, &date );
            _f_set16bitl( de.crtdate, date );           /* if there is realtime clock then creation date could be set from */
            _f_set16bitl( de.crttime, time );           /* if there is realtime clock then creation time could be set from */
            _f_set16bitl( de.lastaccessdate, date );    /* if there is realtime clock then creation date could be set from */
          }

          ret = _f_writedir( vi, &de, file );
          if ( ret )
          {
            return _f_closedir( vi, file, ret );
          }
        }

        if ( pde )
        {
          if ( file->relpos >= sizeof( F_DIRENTRY ) )
          {
            vi->direntrysector = file->pos.sector;
 #if F_DIRCACHE
            (void)psp_memcpy( vi->direntry, vi->dircache + ( ( ( file->pos.sector ) - ( vi->dircache_start ) ) * vi->bootrecord.bytes_per_sector )
                             , vi->bootrecord.bytes_per_sector );
 #else
            (void)psp_memcpy( vi->direntry, file->data, vi->bootrecord.bytes_per_sector );
 #endif
            *pde = (F_DIRENTRY *)( vi->direntry + file->relpos - sizeof( F_DIRENTRY ) );

            pos->cluster = file->pos.cluster;
            pos->pos = file->relpos / sizeof( F_DIRENTRY ) - 1;
            pos->sector = file->pos.sector;
            pos->sectorend = file->pos.sectorend;
          }
          else
          {
            return _f_closedir( vi, file, F_ERR_NOTOPEN );
          }
        }

        return _f_closedir( vi, file, F_NO_ERROR );     /* if ok */
      }
    }
    else
    {
      start = -1;
    }

    num++;
  }
} /* _f_addentry */


/****************************************************************************
 *
 * fn_move
 *
 * move file or directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - filename or directory name (with or without path)
 * newname - new name of the file or directory (with path)
 *
 * RETURNS
 *
 * 0 - if successfully
 * other - if any error
 *
 ***************************************************************************/
int fn_move ( F_MULTI * fm, const char * filename, const char * newname )
{
 #if HCC_UNICODE
  wchar  s1[FN_MAXPATHNAME];
  wchar  s2[FN_MAXPATHNAME];

  /* fn_wmove sets last error */
  return fn_wmove( fm, _towchar( s1, filename ), _towchar( s2, newname ) );
}

int fn_wmove ( F_MULTI * fm, const wchar * filename, const wchar * newname )
{
 #endif
  F_POS        posdir;
  F_POS        posdir2;
  F_POS        pos;
  F_POS        pos2;
  F_VOLUME   * vi;
  F_DIRENTRY * de;
  F_DIRENTRY * de2;
  F_NAME       fsname;
  F_NAME       fsnamenew;
  int          ret;
  F_DIRENTRY   oldde;
  F_LFNINT     lfn;
  F_LFNINT     lfn2;
  FN_FILEINT * file;

 #if F_FILE_CHANGED_EVENT
  ST_FILE_CHANGED  fcold;
  ST_FILE_CHANGED  fcnew;
  char             fcvalid;

  fcvalid = 0;
 #endif

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  if ( _f_setfsname( fm, newname, &fsnamenew ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                          /* invalid name */
  }

  if ( _f_checknamewc( fsnamenew.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                     /* invalid name */
  }

  if ( fsnamenew.drivenum != fsname.drivenum )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );                                            /* can't move on different drive */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  if ( !( _f_findpath( vi, &fsname, &posdir ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  pos.cluster = posdir.cluster;
  pos.sector  = posdir.sector;
  pos.sectorend = posdir.sectorend;
  pos.pos = posdir.pos;

  if ( isonlydotordoubledots( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( isonlydotsandspaces( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  if ( de->attr & F_ATTR_READONLY )
  {
    return fn_setlasterror( fm, F_ERR_ACCESSDENIED );                                    /* readonly */
  }

  (void)psp_memcpy( &oldde, de, sizeof( F_DIRENTRY ) );

  if ( !( _f_findpath( vi, &fsnamenew, &posdir2 ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  pos2.cluster = posdir2.cluster;
  pos2.sector = posdir2.sector;
  pos2.sectorend = posdir2.sectorend;
  pos2.pos = posdir2.pos;

  if ( isonlydotordoubledots( fsnamenew.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( isonlydotsandspaces( fsnamenew.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( _f_findfile( vi, fsnamenew.lname, &pos2, &de2, &lfn2 ) )
  {
    return fn_setlasterror( fm, F_ERR_DUPLICATED );
  }

  if ( oldde.attr & F_ATTR_DIR )
  {
    unsigned long  cluster = _f_getdecluster( vi, &oldde );

    {     /* check if target directory is not in original's subdirectory */
      unsigned long  cl = pos2.cluster;
      F_POS          p;
      F_DIRENTRY   * de3 = (F_DIRENTRY *)( vi->direntry + sizeof( F_DIRENTRY ) * 1 );
      for ( ; ; )
      {
        if ( cl == cluster )
        {
          return fn_setlasterror( fm, F_ERR_INVALIDDIR );
        }

        _f_clustertopos( vi, cl, &p );

        ret = _f_getdirsector( vi, p.sector );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        if ( ( de3->name[0] != '.' ) || ( de3->name[1] != '.' ) || ( de3->name[2] != 32 ) )
        {
          break;
        }

        cl = _f_getdecluster( vi, de3 );
      }
    }


    ret = _f_addentry( vi, &fsnamenew, &posdir2, &de2 );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );          /* couldnt be added */
    }

    (void)psp_memcpy( oldde.name, de2->name, 8 );        /* update name and ext */
    (void)psp_memcpy( oldde.ext, de2->ext, 3 );
    (void)psp_memcpy( (void *)de2, &oldde, sizeof( F_DIRENTRY ) ); /* restore all properties */

 #if SAFEFAT
    SAFEVOLUME
    {
      ret = safe_writede( vi, posdir2.sector, (unsigned short)( posdir2.pos ), de2 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
 #endif
    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );          /* couldnt be written */
    }

 #if F_FILE_CHANGED_EVENT
    if ( f_filechangedevent )
    {
      fcvalid = 1;

      fcold.action = FACTION_RENAMED_OLD_NAME;
      fcold.flags = FFLAGS_DIR_NAME;
      fcold.attr = oldde.attr;
      fcold.ctime = _f_get16bitl( oldde.ctime );
      fcold.cdate = _f_get16bitl( oldde.cdate );
      fcold.filesize = _f_get32bitl( oldde.filesize );

      if ( _f_createfullname( vi, &fsname, fcold.filename, sizeof( fcold.filename ) / sizeof( W_CHAR ) ) )
      {
        fcvalid = 0;
      }

      fcnew.action = FACTION_RENAMED_NEW_NAME;
      fcnew.flags = FFLAGS_DIR_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
      fcnew.attr = oldde.attr;
      fcnew.ctime = _f_get16bitl( oldde.ctime );
      fcnew.cdate = _f_get16bitl( oldde.cdate );
      fcnew.filesize = _f_get32bitl( oldde.filesize );

      if ( _f_createfullname( vi, &fsnamenew, fcnew.filename, sizeof( fcnew.filename ) / sizeof( W_CHAR ) ) )
      {
        fcvalid = 0;
      }
    }

 #endif /* if F_FILE_CHANGED_EVENT */

    pos.cluster = posdir.cluster;
    pos.sector  = posdir.sector;
    pos.sectorend = posdir.sectorend;
    pos.pos = posdir.pos;

    if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
    {
      return fn_setlasterror( fm, F_ERR_NOTFOUND );                                                  /* try to find again to remove */
    }

    ret = _f_removelfn( vi, fsname.drivenum, posdir.cluster, &lfn );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    {
      unsigned long  cluster5 = _f_getdecluster( vi, &oldde );  /* set .. to current */
      file = _f_opendir( vi, fsname.drivenum, cluster5 );
      if ( !file )
      {
        return fn_setlasterror( fm, F_ERR_INVALIDDIR );
      }

      ret = _f_seekdir( vi, file, 1, FN_SEEK_SET );
      if ( ret )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
      }

      ret = _f_readdir( vi, &oldde, file );
      if ( ret )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
      }

      ret = _f_seekdir( vi, file, -1, FN_SEEK_CUR );
      if ( ret )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
      }

      if ( ( oldde.name[0] != '.' ) || ( oldde.name[1] != '.' ) )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, F_ERR_INVALIDDIR ) );
      }

      _f_setdecluster( vi, &oldde, posdir2.cluster );

      ret = _f_writedir( vi, &oldde, file );
      if ( ret )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
      }

      ret = _f_closedir( vi, file, F_NO_ERROR );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
  }
  else
  {
    if ( _f_checklocked( fsname.drivenum, &pos ) )
    {
      return fn_setlasterror( fm, F_ERR_LOCKED );
    }

    ret = _f_addentry( vi, &fsnamenew, &posdir2, &de2 );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );          /* couldnt be added */
    }

    (void)psp_memcpy( oldde.name, de2->name, 8 );        /* update name and ext */
    (void)psp_memcpy( oldde.ext, de2->ext, 3 );
    (void)psp_memcpy( (void *)de2, &oldde, sizeof( F_DIRENTRY ) ); /* restore all properties */

 #if SAFEFAT
    SAFEVOLUME
    {
      ret = safe_writede( vi, posdir2.sector, (unsigned short)( posdir2.pos ), de2 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
 #endif
    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );          /* couldnt be written */
    }

 #if F_FILE_CHANGED_EVENT
    if ( f_filechangedevent )
    {
      fcvalid = 1;

      fcold.action = FACTION_RENAMED_OLD_NAME;
      fcold.flags = FFLAGS_FILE_NAME;
      fcold.attr = oldde.attr;
      fcold.ctime = _f_get16bitl( oldde.ctime );
      fcold.cdate = _f_get16bitl( oldde.cdate );
      fcold.filesize = _f_get32bitl( oldde.filesize );

      if ( _f_createfullname( vi, &fsname, fcold.filename, sizeof( fcold.filename ) / sizeof( W_CHAR ) ) )
      {
        fcvalid = 0;
      }

      fcnew.action = FACTION_RENAMED_NEW_NAME;
      fcnew.flags = FFLAGS_FILE_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
      fcnew.attr = oldde.attr;
      fcnew.ctime = _f_get16bitl( oldde.ctime );
      fcnew.cdate = _f_get16bitl( oldde.cdate );
      fcnew.filesize = _f_get32bitl( oldde.filesize );

      if ( _f_createfullname( vi, &fsnamenew, fcnew.filename, sizeof( fcnew.filename ) / sizeof( W_CHAR ) ) )
      {
        fcvalid = 0;
      }
    }

 #endif /* if F_FILE_CHANGED_EVENT */

    pos.cluster = posdir.cluster;
    pos.sector  = posdir.sector;
    pos.sectorend = posdir.sectorend;
    pos.pos = posdir.pos;

    if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
    {
      return fn_setlasterror( fm, F_ERR_NOTFOUND );                                                  /* try to find again to remove */
    }

    ret = _f_removelfn( vi, fsname.drivenum, posdir.cluster, &lfn );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    if ( fcvalid )
    {
      f_filechangedevent( &fcold );
      f_filechangedevent( &fcnew );
    }
  }

 #endif

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wmove */


/****************************************************************************
 *
 * fn_rename
 *
 * Rename file or directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * oldname - old filename or directory name (with or without path)
 * newname - new name of the file or directory (without path)
 *
 * RETURNS
 *
 * 0 - if successfully
 * other - if any error
 *
 ***************************************************************************/
int fn_rename ( F_MULTI * fm, const char * oldname, const char * newname )
{
 #if HCC_UNICODE
  wchar  s1[FN_MAXPATHNAME];
  wchar  s2[FN_MAXPATHNAME];

  /* fn_wrename sets last error */
  return fn_wrename( fm, _towchar( s1, oldname ), _towchar( s2, newname ) );
}

int fn_wrename ( F_MULTI * fm, const wchar * oldname, const wchar * newname )
{
 #endif
  F_NAME  fsname;
  W_CHAR  name_wp[FN_MAXPATHNAME];                      /* New name with path */
  int     len;
  int     a;
  int     ret;
  W_CHAR  ch;

  ret = _f_setfsname( fm, oldname, &fsname );
  if ( ret == F_NO_ERROR )
  {
    name_wp[0] = F_PATH_SEPARATOR;
    for ( len = 0 ; len < ( FN_MAXPATHNAME - 1 ) ; len++ )         /* Copy pathname */
    {
      if ( !( fsname.path[len] ) )
      {
        break;
      }

      name_wp[len + 1] = fsname.path[len];
    }

    len++;
    if ( len == FN_MAXPATHNAME )
    {
      ret = F_ERR_INVALIDNAME;                          /* resulting pathname doesn't fit into fsname.path */
    }
  }
  else
  {
    ret = F_ERR_INVALIDNAME;
  }

  if ( ret == F_NO_ERROR )
  {
    if ( len )
    {
      name_wp[len++] = F_PATH_SEPARATOR;                /* Put path separator */
    }

    for ( a = 0 ; len < FN_MAXPATHNAME ; len++, a++ )     /* Copy file name */
    {
      ch = newname[a];
      name_wp[len] = ch;

      if ( !ch )
      {
        break;
      }

      if ( ( ch == '\\' ) || ( ch == '/' ) )
      {
        ret = F_ERR_INVALIDNAME;                        /* path not allowed in newname */
        break;
      }
    } /* for( a = 0 .. FN_MAXPATHNAME ) */

    if ( len == FN_MAXPATHNAME )
    {
      ret = F_ERR_INVALIDNAME;                          /* resulting pathname doesn't fit into fsname.path */
    }
  }

  if ( ret == F_NO_ERROR )
  {
 #if HCC_UNICODE
    ret = fn_wmove( fm, oldname, name_wp );
 #else
    ret = fn_move( fm, oldname, name_wp );
 #endif
  }
  else
  {
    ret = fn_setlasterror( fm, ret );
  }

  return ret;
} /* fn_rename */


/****************************************************************************
 *
 * fn_mkdir
 *
 * making a new directory
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * dirname - new directory name
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_mkdir ( F_MULTI * fm, const char * dirname )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wmkdir sets last error*/
  return fn_wmkdir( fm, _towchar( s, dirname ) );
}

int fn_wmkdir ( F_MULTI * fm, const wchar * dirname )
{
 #endif
  F_LFNINT       lfn;
  FN_FILEINT   * f;
  F_POS          posdir;
  F_POS          pos;
  F_DIRENTRY   * de;
  F_NAME         fsname;
  F_VOLUME     * vi;
  unsigned long  cluster;
  unsigned int   a;
  int            ret;
  int            ret_db;

 #if F_FILE_CHANGED_EVENT
  ST_FILE_CHANGED  fc;
 #endif

  if ( _f_setfsname( fm, dirname, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                     /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  if ( !_f_findpath( vi, &fsname, &posdir ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  pos.cluster = posdir.cluster;
  pos.sector  = posdir.sector;
  pos.sectorend = posdir.sectorend;
  pos.pos = posdir.pos;

  if ( isonlydotordoubledots( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( isonlydotsandspaces( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( _f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_DUPLICATED );
  }

  pos.cluster = posdir.cluster;
  pos.sector  = posdir.sector;
  pos.sectorend = posdir.sectorend;
  pos.pos = posdir.pos;

  ret = _f_alloccluster( vi, &cluster );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  ret = _f_addentry( vi, &fsname, &pos, &de );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );        /* couldnt be added */
  }

  de->attr |= F_ATTR_DIR;       /* set as directory */

  _f_setdecluster( vi, de, cluster ); /* new dir */

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_writede( vi, pos.sector, (unsigned short)( pos.pos ), de );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    fc.action = FACTION_ADDED;
    fc.flags = FFLAGS_DIR_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
    fc.attr = de->attr;
    fc.ctime = _f_get16bitl( de->ctime );
    fc.cdate = _f_get16bitl( de->cdate );
    fc.filesize = _f_get32bitl( de->filesize );
  }

 #endif

  f = _f_getintfile( vi, fsname.drivenum );
  if ( !f )
  {
    return fn_setlasterror( fm, F_ERR_NOMOREENTRY );
  }

  _f_clustertopos( vi, cluster, &f->pos );

  de = (F_DIRENTRY *)( f->data );

  _f_initentry( de, ".       ", "   " );
  de->attr = F_ATTR_DIR;              /* set as directory */
  _f_setdecluster( vi, de, cluster ); /* current */
  de++;

  _f_initentry( de, "..      ", "   " );
  de->attr = F_ATTR_DIR;                     /* set as directory */
  _f_setdecluster( vi, de, posdir.cluster ); /* parent */
  de++;

  for ( a = 2 ; a < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; a++, de++ )
  {
    (void)psp_memset( (void *)de, 0, sizeof( F_DIRENTRY ) );
  }

  ret = _f_writesector( vi, f->data, f->pos.sector, 1 );
  if ( ret )
  {
    _f_invalidatedir( vi );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return fn_setlasterror( fm, ret );
  }

  f->pos.sector++;

/*  */
  de = (F_DIRENTRY *)( f->data );

  for ( a = 0 ; a < 2 ; a++, de++ )
  {
    (void)psp_memset( de, 0, sizeof( F_DIRENTRY ) );
  }

  while ( f->pos.sector < f->pos.sectorend )
  {
    de = (F_DIRENTRY *)( f->data );

    while ( ( ret = _f_writesector( vi, f->data, f->pos.sector, 1 ) ) != F_NO_ERROR )
    {
      if ( vi->state != F_STATE_WORKING )
      {
        f->mode = FN_FILE_CLOSE;           /* release fileentry */
        return fn_setlasterror( fm, ret ); /* check if still working volume */
      }

      ret_db = _f_dobadblock( vi, f );
      if ( ret_db )
      {
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return fn_setlasterror( fm, ret );
      }
    }

    if ( ret != F_NO_ERROR )
    {
      _f_invalidatedir( vi );
    }

    f->pos.sector++;
  }

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_setclustervalue( vi, f->pos.cluster, F_CLUSTER_LAST );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

    ret = _f_writefatsector( vi );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

  #if FATCACHE_ENABLE
    ret = _f_fatcache_flush( vi );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

  #endif
  }
 #endif /* if NONSAFEFAT */

  ret = _f_writedirsector( vi ); /* writing  direntry */
  if ( ret )
  {
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return fn_setlasterror( fm, ret );
  }

 #if NONSAFEFAT


/*
    NONSAFEVOLUME
    {
    }
*/
 #endif

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_setcluster( vi, f->pos.cluster, F_CLUSTER_LAST );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) / sizeof( W_CHAR ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif

  f->mode = FN_FILE_CLOSE; /* release fileentry */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wmkdir */


/****************************************************************************
 *
 * fn_filelength
 *
 * Get a file length
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - file whose length is needed
 *
 * RETURNS
 *
 * length of the file or -1 if any error
 *
 ***************************************************************************/
long fn_filelength ( F_MULTI * fm, const char * filename )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  return fn_wfilelength( fm, _towchar( s, filename ) );
}

long fn_wfilelength ( F_MULTI * fm, const wchar * filename )
{
 #endif
  F_LFNINT       lfn;
  F_VOLUME     * vi;
  F_POS          pos;
  F_DIRENTRY   * de;
  F_NAME         fsname;
  unsigned long  ofsize;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return -1;     /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return -1;    /* invalid name */
  }

  if ( _f_getvolume( fm, fsname.drivenum, &vi ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDRIVE );
    return -1;     /* cannot get it */
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
    return -1;
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTFOUND );
    return -1;
  }

  if ( de->attr & F_ATTR_DIR )
  {
    fn_setlasterror_noret( fm, F_ERR_ACCESSDENIED );
    return -1;                  /* directory */
  }

  if ( _f_findopensize( &ofsize, fsname.drivenum, &pos ) )
  {
    fn_setlasterror_noret( fm, F_NO_ERROR );
    return (long)ofsize;
  }

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return (long)_f_get32bitl( de->filesize );
} /* fn_wfilelength */


/****************************************************************************
 *
 * fn_open
 *
 * open a file for reading/writing/appending
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file need to be opened
 * mode - string how to open ("r"-read, "w"-write, "w+"-overwrite, "a"-append
 * safe - SAFE or NONSAFE mode
 * p_name_pos - if not NULL it points to position of the filename in the current
 *              directory (the same structure as the pos field of the F_FIND
 *              structure returned by f_findfirst/f_findnext)
 *
 * RETURNS
 *
 * FN_FILE pointer if successfully
 * 0 - if any error
 *
 ***************************************************************************/

 #if HCC_UNICODE
extern FN_FILE * fn_wopen_sub ( F_MULTI * fm, const wchar * filename, const wchar * mode, char safe, const F_POS * p_name_pos );
 #endif

static FN_FILE * fn_open_sub ( F_MULTI * fm, const char * filename
                              , const char * mode, char safe, const F_POS * p_name_pos )
{
 #if HCC_UNICODE
  wchar  s1[FN_MAXPATHNAME];
  wchar  s2[FN_MAXPATHNAME];
  return fn_wopen_sub( fm, _towchar( s1, filename ), _towchar( s2, mode ), safe, p_name_pos );
}

FN_FILE * fn_wopen_sub ( F_MULTI * fm, const wchar * filename
                        , const wchar * mode, char safe, const F_POS * p_name_pos )
{
 #endif
  FN_FILEINT * fapp = 0;
  FN_FILEINT * f = 0;
  char         m_mode = FN_FILE_CLOSE;
  F_NAME       fsname;
  F_VOLUME   * vi;
  F_DIRENTRY * de;
  F_LFNINT     lfn;
  int          ret;

  if ( mode[0] == 'r' )
  {
    if ( mode[1] == 0 )
    {
      m_mode = FN_FILE_RD;
    }
    else if ( mode[1] == '+' )
    {
      if ( mode[2] == 0 )
      {
        m_mode = FN_FILE_RDP;
      }
    }
  }
  else if ( mode[0] == 'w' )
  {
    if ( mode[1] == 0 )
    {
      m_mode = FN_FILE_WR;
    }
    else if ( mode[1] == '+' )
    {
      if ( mode[2] == 0 )
      {
        m_mode = FN_FILE_WRP;
      }
    }
  }
  else if ( mode[0] == 'a' )
  {
    if ( mode[1] == 0 )
    {
      m_mode = FN_FILE_A;
    }
    else if ( mode[1] == '+' )
    {
      if ( mode[2] == 0 )
      {
        m_mode = FN_FILE_AP;
      }
    }
  }

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return 0;     /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return 0;    /* invalid name */
  }

  if ( _f_getvolume( fm, fsname.drivenum, &vi ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDRIVE );
    return 0;     /* cannot access */
  }

  f = _f_getintfile( vi, fsname.drivenum );
  if ( !f )
  {
    fn_setlasterror_noret( fm, F_ERR_NOMOREENTRY );
    return 0;     /* no more file could be opened  */
  }

  f->state = 0;
  f->syncafile = 0;

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    safe = 0;
  }
 #endif

  if ( safe )
  {
    f->state |= F_FILE_ST_OPENEDSAFETY;
  }

 #if F_FILE_CHANGED_EVENT
  if ( _f_createfullname( vi, &fsname, f->filename, sizeof( f->filename ) / sizeof( W_CHAR ) ) )
  {
    fn_setlasterror_noret( fm, F_ERR_TOOLONGNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

 #endif

  if ( isonlydotordoubledots( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

  if ( isonlydotsandspaces( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

 #if SAFEFAT

  /* reset CF name */
  f->s_name[0] = 0;

 #endif

  switch ( m_mode )
  {
    case FN_FILE_RDP:    /* r+ */
    case FN_FILE_RD:     /* r */

      if ( p_name_pos == NULL )
      {
        if ( !_f_findpath( vi, &fsname, &f->dirpos ) )
        {
          fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
          f->mode = FN_FILE_CLOSE;       /* release fileentry */
          return 0;
        }
      }
      else
      {
        psp_memcpy( &f->dirpos, p_name_pos, sizeof( F_POS ) );  /* start searching at p_name_pos */
      }

      if ( !_f_findfile( vi, fsname.lname, &f->dirpos, &de, &lfn ) )
      {
        fn_setlasterror_noret( fm, F_ERR_NOTFOUND );
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return 0;
      }

      if ( de->attr & F_ATTR_DIR )
      {
        fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
        f->mode = FN_FILE_CLOSE;   /* release fileentry */
        return 0;                  /* directory */
      }

      if ( m_mode == FN_FILE_RDP )
      {
        if ( vi->state == F_STATE_WORKING_WP )
        {
          fn_setlasterror_noret( fm, F_ERR_WRITEPROTECT );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

        if ( de->attr & F_ATTR_READONLY )
        {
          fn_setlasterror_noret( fm, F_ERR_ACCESSDENIED );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

        if ( _f_checklocked( fsname.drivenum, &f->dirpos ) )
        {
          fn_setlasterror_noret( fm, F_ERR_LOCKED );
          f->mode = FN_FILE_CLOSE; /* release fileentry */
          return 0;                /* locked */
        }
      }
      else
      {
        if ( _f_checkreadlocked( vi, fsname.drivenum, &f->dirpos, &fapp ) )
        {
          fn_setlasterror_noret( fm, F_ERR_LOCKED );
          f->mode = FN_FILE_CLOSE; /* release fileentry */
          return 0;                /* locked */
        }
      }

      if ( !fapp )
      {
        f->startcluster = _f_getdecluster( vi, de );

        if ( f->startcluster )
        {
          _f_clustertopos( vi, f->startcluster, &f->pos );

          f->filesize = _f_get32bitl( de->filesize );

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
          NONSAFEFILE( f )
          {
            _fn_initseekdivisor( f, vi );
          }
 #endif
          f->abspos = 0;

          /* forcing seek to read sector */
          ret = _f_fseek( vi, fm, f, 0, 1u, 0 );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }
        }
        else
        {
          f->pos.sector = 0;
          f->pos.sectorend = 0;

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
          NONSAFEFILE( f )
          {
            _fn_initseekdivisor( f, vi );
          }
 #endif
        }
      }
      else
      {
        f->pos.sector = 0;
        f->pos.sectorend = 0;

        f->filesize = fapp->filesize;       /* set all size */
        f->startcluster = 0;
        f->syncafile = fapp;

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
        NONSAFEFILE( f )
        {
          _fn_initseekdivisor( f, vi );
        }
 #endif

 #if SAFEFAT
        SAFEFILE( f )
        {
          ret = cf_opensyncafile( vi, f );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }
        }
 #endif
        if ( fapp->startcluster )
        {
          f->startcluster = fapp->startcluster;
          _f_clustertopos( vi, f->startcluster, &f->pos );

          f->abspos = 0;

          /* forcing seek to read sector */
          ret = _f_fseek( vi, fm, f, 0, 1u, 0 );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }
        }
      }

 #if F_UPDATELASTACCESSDATE
      if ( m_mode == FN_FILE_RD )   /* read mode access time updating, r+ is updated from close */
      {
        uint16_t  date;

        _f_getcurrenttimedate( 0, &date );

        if ( _f_get16bitl( de->lastaccessdate ) != date )
        {
  #if SAFEFAT
          SAFEFILE( f )
          {
            ret = safe_entercommand( vi );
            if ( ret )
            {
              fn_setlasterror_noret( fm, ret );
              f->mode = FN_FILE_CLOSE;             /* release fileentry */
              return 0;
            }
          }
  #endif
          _f_set16bitl( de->lastaccessdate, date );         /* if there is realtime clock then lastaccess date could be set from */
          ret = _f_writedirsector( vi );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE; /* release fileentry */
            return 0;                /* Can't be updated */
          }

  #if SAFEFAT
          SAFEFILE( f )
          {
            ret = safe_writede( vi, f->dirpos.sector, (unsigned short)( f->dirpos.pos ), de );
            if ( ret )
            {
              fn_setlasterror_noret( fm, ret );
              f->mode = FN_FILE_CLOSE;             /* release fileentry */
              return 0;
            }

            ret = safe_ready( vi );
            if ( ret )
            {
              fn_setlasterror_noret( fm, ret );
              f->mode = FN_FILE_CLOSE;             /* release fileentry */
              return 0;
            }

            ret = safe_docommands( vi );
            if ( ret )
            {
              fn_setlasterror_noret( fm, ret );
              f->mode = FN_FILE_CLOSE; /* release fileentry */
              return 0;                /* Can't be updated */
            }
          }
  #endif /* if SAFEFAT */
        }
      }

 #endif /* if F_UPDATELASTACCESSDATE */

      break;


    case FN_FILE_AP:    /* a+ */
    case FN_FILE_A:     /* a */

      if ( vi->state == F_STATE_WORKING_WP )
      {
        fn_setlasterror_noret( fm, F_ERR_WRITEPROTECT );
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return 0;
      }

      if ( p_name_pos == NULL )
      {
        if ( !_f_findpath( vi, &fsname, &f->dirpos ) )
        {
          fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
          f->mode = FN_FILE_CLOSE;       /* release fileentry */
          return 0;
        }
      }
      else
      {
        psp_memcpy( &f->dirpos, p_name_pos, sizeof( F_POS ) );  /* start searching at p_name_pos */
      }

      f->pos.cluster = f->dirpos.cluster;
      f->pos.pos = f->dirpos.pos;
      f->pos.sector = f->dirpos.sector;
      f->pos.sectorend = f->dirpos.sectorend;

      if ( _f_findfile( vi, fsname.lname, &f->dirpos, &de, &lfn ) )
      {
        if ( de->attr & F_ATTR_DIR )
        {
          fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
          f->mode = FN_FILE_CLOSE;     /* release fileentry */
          return 0;                    /* directory */
        }

        if ( de->attr & F_ATTR_READONLY )
        {
          fn_setlasterror_noret( fm, F_ERR_ACCESSDENIED );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

        if ( _f_check_apwr_locked( fsname.drivenum, &f->dirpos, f ) )
        {
          fn_setlasterror_noret( fm, F_ERR_LOCKED );
          f->mode = FN_FILE_CLOSE; /* release fileentry */
          return 0;                /* locked */
        }

        f->startcluster = _f_getdecluster( vi, de );

        f->filesize = _f_get32bitl( de->filesize );
 #if ( F_MAXSEEKPOS && NONSAFEFAT )
        NONSAFEFILE( f )
        {
          _fn_initseekdivisor( f, vi );
        }
 #endif

 #if NONSAFEFAT
        NONSAFEFILE( f )
        {
          if ( f->startcluster )
          {
            _f_clustertopos( vi, f->startcluster, &f->pos );
            f->abspos = 0;

            /* forcing seek to read sector */
            ret = _f_fseek( vi, fm, f, f->filesize, 1u, 0 );
            if ( ret )
            {
              f->mode = FN_FILE_CLOSE;
              fn_setlasterror_noret( fm, ret );
              f->mode = FN_FILE_CLOSE;             /* release fileentry */
              return 0;
            }
          }
          else
          {
            f->pos.sector = 0;
            f->pos.sectorend = 0;

            f->relpos = 0;
            f->abspos = 0;
            f->filesize = 0;
            f->pos.prevcluster = 0;
            f->modified = 0;
          }
        }
 #endif /* if NONSAFEFAT */
      }
      else
      {
        if ( p_name_pos != NULL )
        {
          /* p_name_pos argument was passed -> file should exist */
          fn_setlasterror_noret( fm, F_ERR_NOTFOUND );
          f->mode = FN_FILE_CLOSE;       /* release fileentry */
          return 0;
        }

        f->dirpos.cluster = f->pos.cluster;
        f->dirpos.pos = f->pos.pos;
        f->dirpos.sector = f->pos.sector;
        f->dirpos.sectorend = f->pos.sectorend;

        _f_clustertopos( vi, f->dirpos.cluster, &f->pos );

        ret = _f_addentry( vi, &fsname, &f->dirpos, &de );
        if ( ret )
        {
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE; /* release fileentry */
          return 0;                /* couldnt be added */
        }

        f->relpos = 0;
        f->abspos = 0;
        f->filesize = 0;
        f->startcluster = 0;
        f->pos.prevcluster = 0;
        f->modified = 0;

        de->attr |= F_ATTR_ARC;             /* set as archiv */
        ret = _f_writedirsector( vi );
        if ( ret )
        {
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

 #if SAFEFAT
        SAFEVOLUME              /* _f_addentry(...) alsways runs in SAFE mode so we must
                                 * finish the commands */
        {
          ret = safe_writede( vi, f->dirpos.sector, (unsigned short)( f->dirpos.pos ), de );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }

          ret = safe_ready( vi );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }

          ret = safe_docommands( vi );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }
        }
 #endif /* if SAFEFAT */

        f->startcluster = 0;
        f->pos.sector = 0;
        f->pos.sectorend = 0;

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
        NONSAFEFILE( f )
        {
          _fn_initseekdivisor( f, vi );
        }
 #endif

 #if F_FILE_CHANGED_EVENT
        if ( f_filechangedevent )
        {
          ST_FILE_CHANGED  fc;

          fc.action = FACTION_ADDED;
          fc.flags = FFLAGS_FILE_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
          fc.attr = de->attr;
          fc.ctime = _f_get16bitl( de->ctime );
          fc.cdate = _f_get16bitl( de->cdate );
          fc.filesize = _f_get32bitl( de->filesize );
          psp_memcpy( fc.filename, f->filename, sizeof( fc.filename ) );

          f_filechangedevent( &fc );
        }

 #endif
      }


      break;

    case FN_FILE_WR:     /* w */
    case FN_FILE_WRP:    /* w+ */

      if ( vi->state == F_STATE_WORKING_WP )
      {
        fn_setlasterror_noret( fm, F_ERR_WRITEPROTECT );
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return 0;
      }

      if ( p_name_pos == NULL )
      {
        if ( !_f_findpath( vi, &fsname, &f->dirpos ) )
        {
          fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
          f->mode = FN_FILE_CLOSE;       /* release fileentry */
          return 0;
        }

        _f_clustertopos( vi, f->dirpos.cluster, &f->pos );
      }
      else
      {
        psp_memcpy( &f->dirpos, p_name_pos, sizeof( F_POS ) );  /* start searching at p_name_pos */
        f->pos.cluster = f->dirpos.cluster;
        f->pos.pos = f->dirpos.pos;
        f->pos.sector = f->dirpos.sector;
        f->pos.sectorend = f->dirpos.sectorend;
      }

      if ( _f_findfile( vi, fsname.lname, &f->pos, &de, &lfn ) )
      {
 #if NONSAFEFAT
        unsigned long  cluster = _f_getdecluster( vi, de );        /* exist */
 #endif

        if ( de->attr & F_ATTR_DIR )
        {
          fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
          f->mode = FN_FILE_CLOSE;     /* release fileentry */
          return 0;                    /* directory */
        }

        if ( de->attr & F_ATTR_READONLY )
        {
          fn_setlasterror_noret( fm, F_ERR_ACCESSDENIED );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

        f->startcluster = _f_getdecluster( vi, de );           /* exist */

        f->dirpos.cluster = f->pos.cluster;
        f->dirpos.pos = f->pos.pos;
        f->dirpos.sector = f->pos.sector;
        f->dirpos.sectorend = f->pos.sectorend;

        if ( _f_check_apwr_locked( fsname.drivenum, &f->dirpos, f ) )
        {
          fn_setlasterror_noret( fm, F_ERR_LOCKED );
          f->mode = FN_FILE_CLOSE; /* release fileentry */
          return 0;                /* locked */
        }

 #if NONSAFEFAT
        NONSAFEFILE( f )
        {
          de->filesize[0] = 0;                  /* reset size; */
          de->filesize[1] = 0;                  /* reset size; */
          de->filesize[2] = 0;                  /* reset size; */
          de->filesize[3] = 0;                  /* reset size; */
          de->attr |= F_ATTR_ARC;               /* set as archiv */
          de->clusterlo[0] = 0;                 /* no points anywhere */
          de->clusterlo[1] = 0;                 /* no points anywhere */
          de->clusterhi[0] = 0;                 /* no points anywhere */
          de->clusterhi[1] = 0;                 /* no points anywhere */

          {
            uint16_t  time, date;
            _f_getcurrenttimedate( &time, &date );
            _f_set16bitl( de->crtdate, date );           /* if there is realtime clock then creation date could be set from */
            _f_set16bitl( de->crttime, time );           /* if there is realtime clock then creation time could be set from */
            _f_set16bitl( de->lastaccessdate, date );    /* if there is realtime clock then creation date could be set from */
          }

          ret = _f_writedirsector( vi );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }

  #if F_DELETE_CONTENT
          ret = _f_removechainandcontent( vi, cluster );
  #else
          ret = _f_removechain( vi, cluster );
  #endif
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE; /* release fileentry */
            return 0;                /* remove  */
          }
        }
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
        SAFEFILE( f )
        {
          /* set this flag for updating crttime/crtdate at closing file */
          f->state |= F_FILE_ST_CRTTIME;
        }
 #endif
      }
      else
      {
        if ( p_name_pos != NULL )
        {
          /* p_name_pos argument was passed -> file should exist */
          fn_setlasterror_noret( fm, F_ERR_NOTFOUND );
          f->mode = FN_FILE_CLOSE;       /* release fileentry */
          return 0;
        }

        ret = _f_addentry( vi, &fsname, &f->dirpos, &de );
        if ( ret )
        {
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE; /* release fileentry */
          return 0;                /* couldnt be added */
        }

        f->relpos = 0;
        f->abspos = 0;
        f->filesize = 0;
        f->startcluster = 0;
        f->pos.prevcluster = 0;
        f->modified = 0;

        de->attr |= F_ATTR_ARC;             /* set as archiv */
        ret = _f_writedirsector( vi );
        if ( ret )
        {
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

 #if SAFEFAT
        SAFEVOLUME              /* _f_addentry(...) alsways runs in SAFE mode so we must
                                 * finish the commands */
        {
          ret = safe_writede( vi, f->dirpos.sector, (unsigned short)( f->dirpos.pos ), de );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }

          ret = safe_ready( vi );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }

          ret = safe_docommands( vi );
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE;           /* release fileentry */
            return 0;
          }
        }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
        if ( f_filechangedevent )
        {
          ST_FILE_CHANGED  fc;

          fc.action = FACTION_ADDED;
          fc.flags = FFLAGS_FILE_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
          fc.attr = de->attr;
          fc.ctime = _f_get16bitl( de->ctime );
          fc.cdate = _f_get16bitl( de->cdate );
          fc.filesize = _f_get32bitl( de->filesize );
          psp_memcpy( fc.filename, f->filename, sizeof( fc.filename ) );

          f_filechangedevent( &fc );
        }

 #endif
      }

 #if NONSAFEFAT
      NONSAFEFILE( f )
      {
        f->startcluster = 0;
        f->pos.sector = 0;
        f->pos.sectorend = 0;
      }
 #endif

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
      NONSAFEFILE( f )
      {
        _fn_initseekdivisor( f, vi );
      }
 #endif
      break;

    default:
      fn_setlasterror_noret( fm, F_ERR_NOTUSEABLE );
      f->mode = FN_FILE_CLOSE; /* release fileentry */
      return 0;                /* invalid mode */
  } /* switch */

 #if SAFEFAT
  SAFEFILE( f )
  {
    if ( ( m_mode == FN_FILE_WRP ) || ( m_mode == FN_FILE_WR ) )
    {
      /* create cluster file, but CFN is empty (auto seteof and removechain) */
      ret = cf_create( vi, f, 0, 0 );
      if ( ret )
      {
        cf_remove( vi, f->s_name );
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE; /* release fileentry */
        return 0;                /* couldnt be added */
      }

      f->startcluster = 0;
      f->pos.sector = 0;
      f->pos.sectorend = 0;
    }
    else if ( ( m_mode == FN_FILE_A ) || ( m_mode == FN_FILE_AP ) )
    {
      /* create both CFO and CFN */
      ret = cf_create( vi, f, 1, 0 );
      if ( ret )
      {
        cf_remove( vi, f->s_name );
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE; /* release fileentry */
        return 0;                /* couldnt be added */
      }

      /* seek to end */
      if ( f->startcluster )
      {
        _f_clustertopos( vi, f->startcluster, &f->pos );

        /* forcing seek to read sector */
        ret = _f_fseek( vi, fm, f, f->filesize, 1u, 0 );
        if ( ret )
        {
          cf_remove( vi, f->s_name );
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }
      }
      else
      {
        f->pos.sector = 0;
        f->pos.sectorend = 0;
      }
    }
    else if ( m_mode == FN_FILE_RDP )
    {
      /* create both CFO and CFN */
      ret = cf_create( vi, f, 1, 0 );
      if ( ret )
      {
        cf_remove( vi, f->s_name );
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE; /* release fileentry */
        return 0;                /* couldnt be added */
      }
    }
  }
 #endif /* if SAFEFAT */

 #if !USE_MALLOC
  f->WrDataCache.pos = f->WrDataCache.posbuf;
 #endif

  if ( ( m_mode == FN_FILE_A ) || ( m_mode == FN_FILE_AP ) || ( m_mode == FN_FILE_WR ) || ( m_mode == FN_FILE_WRP ) )
  {
    /* set r files syncafile */
    _f_setsyncafile( vi, f );
  }

  f->mode = m_mode; /*  set proper value, lock it  */

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return (FN_FILE *)( f->file.reference );
} /* fn_wopen_sub */

FN_FILE * fn_open ( F_MULTI * fm, const char * filename, const char * mode )
{
  return fn_open_sub( fm, filename, mode, 1, NULL );
}

 #if ( SAFEFAT && NONSAFEFAT )
FN_FILE * fn_open_nonsafe ( F_MULTI * fm, const char * filename, const char * mode )
{
  return fn_open_sub( fm, filename, mode, 0, NULL );
}
 #endif


 #if HCC_UNICODE
FN_FILE * fn_wopen ( F_MULTI * fm, const wchar * filename, const wchar * mode )
{
  return fn_wopen_sub( fm, filename, mode, 1, NULL );
}

  #if ( SAFEFAT && NONSAFEFAT )
FN_FILE * fn_wopen_nonsafe ( F_MULTI * fm, const wchar * filename, const wchar * mode )
{
  return fn_wopen_sub( fm, filename, mode, 0, NULL );
}
  #endif
 #endif


FN_FILE * fn_open_pos ( F_MULTI * fm, const char * filename, const char * mode, const F_POS * p_pos )
{
  return fn_open_sub( fm, filename, mode, 1, p_pos );
}


/****************************************************************************
 *
 * fn_stat
 *
 * get status information on a file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file time and date wanted to be retrive
 * stat - pointer where to store information
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_stat ( F_MULTI * fm, const char * filename, F_STAT * stat )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wstat sets last error */
  return fn_wstat( fm, _towchar( s, filename ), stat );
}

int fn_wstat ( F_MULTI * fm, const wchar * filename, F_STAT * stat )
{
 #endif
  F_LFNINT       lfn;
  F_POS          pos;
  F_VOLUME     * vi;
  F_DIRENTRY   * de;
  F_NAME         fsname;
  int            ret;
  unsigned long  ofsize;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  stat->filesize = _f_get32bitl( de->filesize );
  stat->createdate = _f_get16bitl( de->crtdate );
  stat->createtime = _f_get16bitl( de->crttime );
  stat->modifieddate = _f_get16bitl( de->cdate );
  stat->modifiedtime = _f_get16bitl( de->ctime );
  stat->lastaccessdate = _f_get16bitl( de->lastaccessdate );
  stat->attr = de->attr;
  stat->drivenum = fsname.drivenum;

  if ( _f_findopensize( &ofsize, fsname.drivenum, &pos ) )
  {
    stat->filesize = ofsize;
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wstat */


/****************************************************************************
 *
 * fn_settimedate
 *
 * set a file time and date
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file time and date wanted to be set
 * ctime - new ctime of the file
 * cdate - new cdate of the file
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_settimedate ( F_MULTI * fm, const char * filename, unsigned short ctime, unsigned short cdate )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wsettimedate sets last error */
  return fn_wsettimedate( fm, _towchar( s, filename ), ctime, cdate );
}

int fn_wsettimedate ( F_MULTI * fm, const wchar * filename, unsigned short ctime, unsigned short cdate )
{
 #endif
  F_LFNINT     lfn;
  F_POS        pos;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

  _f_set16bitl( de->ctime, ctime );
  _f_set16bitl( de->cdate, cdate );

  ret = _f_writedirsector( vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_writede( vi, pos.sector, (unsigned short)( pos.pos ), de );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    ST_FILE_CHANGED  fc;

    fc.action = FACTION_MODIFIED;

    if ( de->attr & F_ATTR_DIR )
    {
      fc.flags = FFLAGS_DIR_NAME | FFLAGS_LAST_WRITE;
    }
    else
    {
      fc.flags = FFLAGS_FILE_NAME | FFLAGS_LAST_WRITE;
    }

    fc.attr = de->attr;
    fc.ctime = _f_get16bitl( de->ctime );
    fc.cdate = _f_get16bitl( de->cdate );
    fc.filesize = _f_get32bitl( de->filesize );

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) / sizeof( W_CHAR ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wsettimedate */


/****************************************************************************
 *
 * fn_gettimedate
 *
 * get a file time and date
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file time and date wanted to be retrive
 * pctime - ctime of the file where to store
 * pcdate - cdate of the file where to store
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_gettimedate ( F_MULTI * fm, const char * filename, unsigned short * pctime, unsigned short * pcdate )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wgettimedate sets last error */
  return fn_wgettimedate( fm, _towchar( s, filename ), pctime, pcdate );
}

int fn_wgettimedate ( F_MULTI * fm, const wchar * filename, unsigned short * pctime, unsigned short * pcdate )
{
 #endif
  F_LFNINT     lfn;
  F_POS        pos;
  F_VOLUME   * vi;
  F_DIRENTRY * de;
  F_NAME       fsname;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }


  if ( pctime )
  {
    *pctime = _f_get16bitl( de->ctime );
  }

  if ( pcdate )
  {
    *pcdate = _f_get16bitl( de->cdate );
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wgettimedate */


/****************************************************************************
 *
 * fn_delete
 *
 * delete a file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - file which wanted to be deleted (with or without path)
 * delcontent - flag if content also need to be deleted
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_delete ( F_MULTI * fm, const char * filename, unsigned char delcontent )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wdelete sets last error */
  return fn_wdelete( fm, _towchar( s, filename ), delcontent );
}

int fn_wdelete ( F_MULTI * fm, const wchar * filename, unsigned char delcontent )
{
 #endif
  F_LFNINT     lfn;
  F_POS        dirpos, pos;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  if ( !( _f_findpath( vi, &fsname, &dirpos ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  (void)psp_memcpy( (void *)&pos, (void *)&dirpos, sizeof( F_POS ) ); /* copy directory pos */

  if ( isonlydotordoubledots( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( isonlydotsandspaces( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  if ( de->attr & F_ATTR_DIR )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );                                 /* directory */
  }

  if ( de->attr & F_ATTR_READONLY )
  {
    return fn_setlasterror( fm, F_ERR_ACCESSDENIED );                                    /* readonly */
  }

  if ( _f_checklocked( fsname.drivenum, &pos ) )
  {
    return fn_setlasterror( fm, F_ERR_LOCKED );
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

  ret = _f_removelfn( vi, fsname.drivenum, dirpos.cluster, &lfn );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    if ( !delcontent )
    {
      ret = _f_removechain( vi, _f_getdecluster( vi, de ) );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
    else
    {
  #if F_DELETE_CONTENT
      ret = _f_removechainandcontent( vi, _f_getdecluster( vi, de ) );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

  #else
      return fn_setlasterror( fm, F_ERR_NOTAVAILABLE );
  #endif
    }

  #if FATCACHE_ENABLE
    ret = _f_fatcache_flush( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

  #endif
  }
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
  SAFEVOLUME
  {
    if ( !delcontent )
    {
      ret = safe_deletechain( vi, _f_getdecluster( vi, de ), 1, 0 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
    else
    {
  #if F_DELETE_CONTENT
      ret = safe_deletechain( vi, _f_getdecluster( vi, de ), 1, 1 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

  #else
      return fn_setlasterror( fm, F_ERR_NOTAVAILABLE );
  #endif
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    ST_FILE_CHANGED  fc;

    fc.action = FACTION_REMOVED;
    fc.flags = FFLAGS_FILE_NAME;
    fc.attr = 0;
    fc.ctime = _f_get16bitl( de->ctime );
    fc.cdate = _f_get16bitl( de->cdate );
    fc.filesize = _f_get32bitl( de->filesize );

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) / sizeof( W_CHAR ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wdelete */


/****************************************************************************
 *
 * fn_getattr
 *
 * get file attribute
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file attribute is needed
 * attr - pointer to a characterter where to store attribute information
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_getattr ( F_MULTI * fm, const char * filename, unsigned char * attr )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /*fn_wgetattr sets last error */
  return fn_wgetattr( fm, _towchar( s, filename ), attr );
}

int fn_wgetattr ( F_MULTI * fm, const wchar * filename, unsigned char * attr )
{
 #endif
  F_LFNINT     lfn;
  F_POS        pos;
  F_VOLUME   * vi;
  F_DIRENTRY * de;
  F_NAME       fsname;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  if ( attr )
  {
    *attr = de->attr;
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wgetattr */


/****************************************************************************
 *
 * fn_setattr
 *
 * set attribute of a file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file attribute set
 * attr - new attribute of the file
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_setattr ( F_MULTI * fm, const char * filename, unsigned char attr )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wsetattr set last error */
  return fn_wsetattr( fm, _towchar( s, filename ), attr );
}

int fn_wsetattr ( F_MULTI * fm, const wchar * filename, unsigned char attr )
{
 #endif
  F_LFNINT     lfn;
  F_POS        pos;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &de, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  attr &= F_ATTR_HIDDEN | F_ATTR_READONLY | F_ATTR_ARC | F_ATTR_SYSTEM; /* keep only valid bits */

  attr |= de->attr & ( F_ATTR_DIR | F_ATTR_VOLUME ); /* keep some original */

  if ( de->attr == attr )
  {
    return fn_setlasterror( fm, F_NO_ERROR );                   /* its the same */
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

  de->attr = attr;

  ret = _f_writedirsector( vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_writede( vi, pos.sector, (unsigned short)( pos.pos ), de );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    ST_FILE_CHANGED  fc;

    fc.action = FACTION_MODIFIED;

    if ( de->attr & F_ATTR_DIR )
    {
      fc.flags = FFLAGS_DIR_NAME | FFLAGS_ATTRIBUTES;
    }
    else
    {
      fc.flags = FFLAGS_FILE_NAME | FFLAGS_ATTRIBUTES;
    }

    fc.attr = de->attr;
    fc.ctime = _f_get16bitl( de->ctime );
    fc.cdate = _f_get16bitl( de->cdate );
    fc.filesize = _f_get32bitl( de->filesize );

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) / sizeof( W_CHAR ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wsetattr */


/****************************************************************************
 *
 * fn_rmdir
 *
 * Remove directory, only could be removed if empty
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * dirname - which directory needed to be removed
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_rmdir ( F_MULTI * fm, const char * dirname )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wrmdir sets last error */
  return fn_wrmdir( fm, _towchar( s, dirname ) );
}

int fn_wrmdir ( F_MULTI * fm, const wchar * dirname )
{
 #endif
  F_LFNINT       lfn;
  F_POS          dirpos, pos;
  F_DIRENTRY   * pde;
  F_NAME         fsname;
  F_VOLUME     * vi;
  FN_FILEINT   * file;
  unsigned long  dircluster;
  int            ret;

  if ( _f_setfsname( fm, dirname, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                     /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  if ( !( _f_findpath( vi, &fsname, &dirpos ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  (void)psp_memcpy( (void *)&pos, (void *)&dirpos, sizeof( F_POS ) ); /* copy directory pos */

  if ( isonlydotordoubledots( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( isonlydotsandspaces( fsname.lname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( !_f_findfile( vi, fsname.lname, &pos, &pde, &lfn ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  if ( !( pde->attr & F_ATTR_DIR ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );                                     /* not a directory */
  }

  if ( pde->attr & F_ATTR_READONLY )
  {
    return fn_setlasterror( fm, F_ERR_ACCESSDENIED );
  }

  dircluster = _f_getdecluster( vi, pde );

  file = _f_opendir( vi, fsname.drivenum, dircluster );
  if ( !file )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  for ( ; ; )
  {
    F_DIRENTRY  de;
    char        ch;

    ret = _f_readdir( vi, &de, file );
    if ( ret == F_ERR_EOF )
    {
      break;
    }

    if ( ret )
    {
      return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
    }

    ch = de.name[0];
    if ( !ch )
    {
      break;             /* last entry */
    }

    if ( ch == F_DELETED_CHAR )
    {
      continue;                           /* deleted */
    }

    if ( ( de.name[0] == '.' ) && ( de.name[1] == ' ' ) )
    {
      continue;
    }

    if ( ( de.name[0] == '.' ) && ( de.name[1] == '.' ) && ( de.name[2] == ' ' ) )
    {
      continue;
    }

    return fn_setlasterror( fm, _f_closedir( vi, file, F_ERR_NOTEMPTY ) ); /* something is there */
  }

  ret = _f_closedir( vi, file, F_NO_ERROR );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

  ret = _f_removelfn( vi, fsname.drivenum, dirpos.cluster, &lfn );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_removechain( vi, dircluster );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

  #if FATCACHE_ENABLE
    ret = _f_fatcache_flush( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

  #endif
  }
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_deletechain( vi, dircluster, 1, 0 );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if SAFEFAT */

 #if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    ST_FILE_CHANGED  fc;

    fc.action = FACTION_REMOVED;
    fc.flags = FFLAGS_DIR_NAME;
    fc.attr = 0;
    fc.ctime = 0;
    fc.cdate = 0;
    fc.filesize = 0;

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) / sizeof( W_CHAR ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_wrmdir */


/****************************************************************************
 *
 * fn_getlabel
 *
 * get a label of a media
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - drive number which label's is needed
 * label - char pointer where to store label
 * len - length of label buffer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_getlabel ( F_MULTI * fm, int drivenum, char * label, long len )
{
  char         tmplabel[11];
  long         a;
  F_VOLUME   * vi;
  int          ret;
  FN_FILEINT * file;

  if ( !len )
  {
    return fn_setlasterror( fm, F_NO_ERROR );         /* how to store volume name? */
  }

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  (void)psp_memcpy( tmplabel, vi->bootrecord.volume_name, 11 );

  file = _f_opendir( vi, drivenum, 0 ); /* open root; */
  if ( !file )
  {
    return fn_setlasterror( fm, F_ERR_READ );
  }

  for ( ; ; )
  {
    F_DIRENTRY  de;

    ret = _f_readdir( vi, &de, file );
    if ( ret == F_ERR_EOF )
    {
      break;
    }

    if ( ret )
    {
      break;
    }

    if ( !de.name[0] )
    {
      break;                                             /* empty,last */
    }

    if ( de.name[0] == F_DELETED_CHAR )
    {
      continue;                                   /* deleted */
    }

    if ( de.attr == F_ATTR_VOLUME )
    {
      (void)psp_memcpy( tmplabel, de.name, 8 );
      (void)psp_memcpy( tmplabel + 8, de.ext, 3 );
      break;
    }
  }

  ret = _f_closedir( vi, file, F_NO_ERROR );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  len--;
  for ( a = 0 ; a < 11 && a < len ; a++ )
  {
    char  ch = tmplabel[a];
    if ( ( ch >= 'a' ) && ( ch <= 'z' ) )
    {
      ch += 'A' - 'a';
    }

    label[a] = tmplabel[a];
  }

  label[a] = 0;    /* terminate it, this is ok because of len--! */

  for ( ; a >= 0 ; a-- )
  {   /* cut the spaces */
    if ( label[a] <= 32 )
    {
      label[a] = 0;
    }
    else
    {
      break;
    }
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_getlabel */


/****************************************************************************
 *
 * fn_setlabel
 *
 * set a label of a media
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - drive number which label's need to be set
 * label - new label for the media
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_setlabel ( F_MULTI * fm, int drivenum, const char * label )
{
  int          ret;
  char         tmplabel[11];
  int          a, b;
  F_VOLUME   * vi;
  FN_FILEINT * file;
  F_POS        pos;
  F_NAME       fsname;
  F_DIRENTRY * pde;

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  for ( a = b = 0 ; a < 11 ; a++ )
  {
    char  ch = label[b];
    if ( ( ch >= 'a' ) && ( ch <= 'z' ) )
    {
      ch += 'A' - 'a';
    }

    if ( ch >= 32 )
    {
      b++;
    }
    else
    {
      ch = 32;
    }

    tmplabel[a] = ch;
  }

  file = _f_opendir( vi, drivenum, 0 ); /* open root; */
  if ( !file )
  {
    return fn_setlasterror( fm, F_ERR_READ );
  }

  for ( ; ; )
  {
    F_DIRENTRY  de;

    ret = _f_readdir( vi, &de, file );
    if ( ret == F_ERR_EOF )
    {
      break;
    }

    if ( ret )
    {
      return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
    }

    if ( !de.name[0] )
    {
      break;                                         /* empty, last */
    }

    if ( de.name[0] == F_DELETED_CHAR )
    {
      continue;                                   /* deleted */
    }

    if ( de.attr == F_ATTR_VOLUME )
    {
 #if SAFEFAT
      SAFEVOLUME
      {
        ret = safe_entercommand( vi );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }
      }
 #endif

      (void)psp_memcpy( (void *)( de.name ), (void *)tmplabel, 8 );
      (void)psp_memcpy( (void *)( de.ext ), (void *)( tmplabel + 8 ), 3 );

      ret = _f_seekdir( vi, file, -1, FN_SEEK_CUR );
      if ( ret )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
      }

      ret = _f_writedir( vi, &de, file );
      if ( ret )
      {
        return fn_setlasterror( fm, _f_closedir( vi, file, ret ) );
      }

      ret = _f_closedir( vi, file, F_NO_ERROR );

 #if SAFEFAT
      SAFEVOLUME
      {
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        ret = safe_ready( vi );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        ret = safe_docommands( vi );
      }
 #endif

      return fn_setlasterror( fm, ret );
    }
  }

  ret = _f_closedir( vi, file, F_NO_ERROR );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  pos.cluster = 0u;
  _f_clustertopos( vi, 0, &pos );

  fsname.drivenum = drivenum;
  fsname.path[0] = 0;
  fsname.lname[0] = 'X';    /* for dummy */
  fsname.lname[1] = 0;

  if ( _f_addentry( vi, &fsname, &pos, &pde ) )
  {
    return fn_setlasterror( fm, F_ERR_NOMOREENTRY );                                       /* couldnt be added */
  }

  _f_initentry( pde, tmplabel, tmplabel + 8 );
  pde->attr = F_ATTR_VOLUME;

  ret = _f_writedirsector( vi );

 #if SAFEFAT
  SAFEVOLUME
  {
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_writede( vi, pos.sector, (unsigned short)( pos.pos ), pde );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
  }
 #endif /* if SAFEFAT */

  return fn_setlasterror( fm, ret );
} /* fn_setlabel */


/****************************************************************************
 *
 * fn_truncate
 *
 * truncate a file to a specified length, filepointer will be set to the
 * end
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filename - which file need to be truncated
 * length - length of new file
 *
 * RETURNS
 *
 * filepointer or zero if fails
 *
 ***************************************************************************/
FN_FILE * fn_truncate ( F_MULTI * fm, const char * filename, unsigned long length )
{
 #if HCC_UNICODE
  wchar  s[FN_MAXPATHNAME];

  /* fn_wtruncate sets last error */
  return fn_wtruncate( fm, _towchar( s, filename ), length );
}

FN_FILE * fn_wtruncate ( F_MULTI * fm, const wchar * filename, unsigned long length )
{
 #endif
  F_LFNINT     lfn;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  char         m_mode = FN_FILE_WRP;
  FN_FILEINT * f = 0;
  int          ret;

 #if HCC_UNICODE
  if ( length == 0 )
  {
    wchar  mode[3];
    mode[0] = 'w';
    mode[1] = '+';
    mode[2] = 0;

    /* fn_wopen sets last error code */
    return fn_wopen( fm, filename, mode );
  }

 #else

  /* fn_open sets last error code */
  if ( length == 0 )
  {
    return fn_open( fm, filename, "w+" );
  }

 #endif /* if HCC_UNICODE */
  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return 0;     /* invalid name */
  }

  if ( _f_checknamewc( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return 0;    /* invalid name */
  }

  if ( _f_getvolume( fm, fsname.drivenum, &vi ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDRIVE );
    return 0;     /* cant open any */
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    fn_setlasterror_noret( fm, F_ERR_WRITEPROTECT );
    return 0;
  }

  f = _f_getintfile( vi, fsname.drivenum );
  if ( !f )
  {
    fn_setlasterror_noret( fm, F_ERR_NOMOREENTRY );
    return 0;     /* no more file could be opened  */
  }

  f->relpos = 0;
  f->abspos = 0;
  f->filesize = 0;
  f->pos.prevcluster = 0;
  f->modified = 0;
  f->state = 0;
  f->syncafile = 0;

 #if SAFEFAT
  SAFEVOLUME
  {
    f->state |= F_FILE_ST_OPENEDSAFETY;
  }
 #endif

  if ( isonlydotordoubledots( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

  if ( isonlydotsandspaces( fsname.lname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

  if ( !_f_findpath( vi, &fsname, &f->dirpos ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

  if ( !_f_findfile( vi, fsname.lname, &f->dirpos, &de, &lfn ) )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTFOUND );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

 #if F_FILE_CHANGED_EVENT
  if ( _f_createfullname( vi, &fsname, f->filename, sizeof( f->filename ) / sizeof( W_CHAR ) ) )
  {
    fn_setlasterror_noret( fm, F_ERR_TOOLONGNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

 #endif

  if ( _f_checklocked( fsname.drivenum, &f->dirpos ) )
  {
    fn_setlasterror_noret( fm, F_ERR_LOCKED );
    f->mode = FN_FILE_CLOSE; /* release fileentry */
    return 0;                /* locked */
  }

  if ( de->attr & F_ATTR_DIR )
  {
    fn_setlasterror_noret( fm, F_ERR_ACCESSDENIED );
    f->mode = FN_FILE_CLOSE; /* release fileentry */
    return 0;                /* directory */
  }

  f->startcluster = _f_getdecluster( vi, de );

  if ( f->startcluster )
  {
    unsigned long  slen;

    _f_clustertopos( vi, f->startcluster, &f->pos );

    f->filesize = _f_get32bitl( de->filesize );

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
    NONSAFEFILE( f )
    {
      _fn_initseekdivisor( f, vi );
    }
 #endif


    if ( length > f->filesize )
    {
      slen = f->filesize;
    }
    else
    {
      slen = length;
    }

    f->abspos = 0;

    /* forcing seek to read sector */
    ret = _f_fseek( vi, fm, f, slen, 1u, 0 );
    if ( ret )
    {
      fn_setlasterror_noret( fm, ret );
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return 0;
    }
  }
  else
  {
    f->pos.sector = 0;
    f->pos.sectorend = 0;

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
    NONSAFEFILE( f )
    {
      _fn_initseekdivisor( f, vi );
    }
 #endif
  }

  if ( length < f->filesize )
  {
 #if NONSAFEFAT
    NONSAFEFILE( f )
    {
      unsigned long  cluster;

      ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
      if ( ret )
      {
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return 0;
      }

  #if F_DELETE_CONTENT
      ret = _f_removechainandcontent( vi, cluster );
  #else
      ret = _f_removechain( vi, cluster );
  #endif
      if ( ret )
      {
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return 0;
      }

      ret = _f_setclustervalue( vi, f->pos.cluster, F_CLUSTER_LAST );
      if ( ret )
      {
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE;       /* release fileentry */
        return 0;
      }
    }
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
    SAFEFILE( f )
    {
      /* create both CFO and CFN, CFN is till f->pos.cluster is reached */
      ret = cf_create( vi, f, 1, f->pos.cluster );
      if ( ret )
      {
        cf_remove( vi, f->s_name );
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE; /* release fileentry */
        return 0;                /* couldnt be added */
      }
    }
 #endif

    f->filesize = length;

 #if ( F_MAXSEEKPOS && NONSAFEFAT )
    NONSAFEFILE( f )
    {
      _fn_removeseekpos( f, vi );
    }
 #endif

 #if !USE_MALLOC
    f->WrDataCache.pos = f->WrDataCache.posbuf;
 #endif
  }
  else if ( length > f->filesize )
  {
    unsigned long  remainingbytes = length - f->filesize;

 #if SAFEFAT
    SAFEFILE( f )
    {
      /* create both CFO and CFN */
      ret = cf_create( vi, f, 1, 0 );
      if ( ret )
      {
        cf_remove( vi, f->s_name );
        fn_setlasterror_noret( fm, ret );
        f->mode = FN_FILE_CLOSE; /* release fileentry */
        return 0;                /* couldnt be added */
      }
    }
 #endif

 #if !USE_MALLOC
    f->WrDataCache.pos = f->WrDataCache.posbuf;
 #endif

    f->mode = m_mode;   /*  lock it  */

    ret = _f_writezeros( vi, fm, f, remainingbytes );
    if ( ret )
    {
 #if SAFEFAT
      SAFEFILE( f )
      {
        cf_remove( vi, f->s_name );
      }
 #endif

      /* write zeros function removed wrdatacache pos area */
      fn_setlasterror_noret( fm, ret );
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return 0;
    }
  }

  f->mode = m_mode; /*  set proper mode, lock it  */

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return (FN_FILE *)( f->file.reference );
} /* fn_wtruncate */


/****************************************************************************
 *
 * end of fat_lfn.c
 *
 ***************************************************************************/

#endif /*  LFN_ENABLE  */

