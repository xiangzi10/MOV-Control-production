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


#if !LFN_ENABLE


/****************************************************************************
 *
 *  THIS MODULE IS FOR FAT WITHOUT LONG FILE NAMES ONLY 8+3 NAMES
 *  PLEASE CHECK API_FAT.H FOR LFN_ENABLE DECLARATION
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

/*** local function definition ***/
static void _f_invalidatedir ( F_VOLUME * vi );
static int _f_cmp_wname ( const char * wname, const char * name );
static int _f_addentry ( F_VOLUME * vi, F_NAME * fsname, F_POS * pos, F_DIRENTRY * * pde );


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

 #if NONSAFEFAT

int _f_writedirsector ( F_VOLUME * vi )
{
  int  ret;

  ret = F_ERR_INVALIDSECTOR;

  if ( vi->direntrysector != (unsigned long)( -1 ) )
  {
    ret = _f_writesector( vi, vi->direntry, vi->direntrysector, 1 );
    if ( ret != F_NO_ERROR )
    {
      _f_invalidatedir( vi );
    }
  }

  return ret;
}

 #endif /* if NONSAFEFAT */


/****************************************************************************
 *
 * _f_checknameinv
 *
 * checking name special characters
 *
 * INPUTS
 *
 * name - filename (e.g.: filename)
 * len - length to check
 *
 * RETURNS
 *
 * 0 - if no contains invalid character
 * other - if contains any invalid character
 *
 ***************************************************************************/
static int _f_checknameinv ( const char * name, int len )
{
  uint32_t  inspace;
  uint32_t  idx;

 #if F_SHIFT_JIS_SUPPORT
  uint32_t  shjis_1st;
 #endif
  char      ch;

  inspace = 0u;
 #if F_SHIFT_JIS_SUPPORT
  shjis_1st = 0u;
 #endif
  for ( idx = 0u ; idx < (uint32_t)len || ( len == -1 ) ; idx++ )
  {
    ch = name[idx];

 #if F_SHIFT_JIS_SUPPORT
    if ( shjis_1st == 0u )
 #endif
    {
      if ( !ch )
      {
        if ( len == -1 )
        {
          return 0;                  /* terminated normally */
        }
        else
        {
          return 1;                  /* zero char in the name */
        }
      }

      if ( !inspace )
      {
        if ( ch == ' ' )
        {
          inspace = 1u;               /* cannot be space inside the name */
        }

        if ( ( ch > 0 ) && ( ch < 0x20 ) )
        {
          return 1;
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

        if ( ch == F_DRIVE_SEPARATOR )
        {
          return 1;
        }

        if ( ch == 34 )
        {
          return 1;                 /* " */
        }

 #if F_SHIFT_JIS_SUPPORT
        if ( shjis_valid_1st( (uint8_t)ch ) )
        {
          shjis_1st = 1u;
        }

 #endif /* F_SHIFT_JIS_SUPPORT */
      }
      else if ( ch != ' ' )
      {
        return 1;                     /* no inspace allowed */
      }
    }

 #if F_SHIFT_JIS_SUPPORT

    else
    {
      if ( !shjis_valid_2nd( (uint8_t)ch ) )
      {
        return 1;                         /* error: invalid SHIFT JIS code */
      }
      else
      {
        shjis_1st = 0u;
      }
    }
 #endif
  }

 #if F_SHIFT_JIS_SUPPORT
  return shjis_1st;                     /* will signal error if there's an incomplete SHIFT_JIS character at the end */
 #else
  return 0;
 #endif
} /* _f_checknameinv */


/****************************************************************************
 *
 * _f_checkname
 *
 * checking filename and extension for special characters
 *
 * INPUTS
 *
 * name - filename (e.g.: filename)
 * ext - extension of file (e.g.: txt)
 *
 * RETURNS
 *
 * 0 - if no contains invalid character
 * other - if contains any invalid character
 *
 ***************************************************************************/
static int _f_checkname ( char * name, char * ext )
{
 #if !F_SHIFT_JIS_SUPPORT
  if ( name[0] == F_DELETED_CHAR )
  {
    return 1;                              /* cannot start with this char! */
  }

 #endif

  if ( _f_checknameinv( name, F_MAXSNAME ) )
  {
    return 1;
  }

  if ( _f_checknameinv( ext, F_MAXSEXT ) )
  {
    return 1;
  }

  return 0;
} /* _f_checkname */


/****************************************************************************
 *
 * _f_checknamewc
 *
 * checking filename and extension for wildcard character
 *
 * INPUTS
 *
 * name - filename (e.g.: filename)
 * ext - extension of file (e.g.: txt)
 *
 * RETURNS
 *
 * 0 - if no contains wildcard character (? or *)
 * other - if contains any wildcard character
 *
 ***************************************************************************/
static int _f_checknamewc ( char * name, char * ext )
{
  int  a = 0;

  for ( a = 0 ; a < F_MAXSNAME ; a++ )
  {
    char  ch = name[a];
    if ( ch == '?' )
    {
      return 1;
    }

    if ( ch == '*' )
    {
      return 1;
    }
  }

  for ( a = 0 ; a < F_MAXSEXT ; a++ )
  {
    char  ch = ext[a];
    if ( ch == '?' )
    {
      return 1;
    }

    if ( ch == '*' )
    {
      return 1;
    }
  }

  return _f_checkname( name, ext );
} /* _f_checknamewc */


/****************************************************************************
 *
 * _f_setnameext
 *
 * convert a string into filename and extension separatelly, the terminator
 * character could be zero char, '/' or '\'
 *
 * INPUTS
 *
 * s - source string (e.g.: hello.txt)
 * name - where to store name (this array size has to be F_MAXSNAME (8))
 * ext - where to store extension (this array size has to be F_MAXSEXT (3))
 *
 * RETURNS
 *
 * length of the used bytes from source string array
 *
 ***************************************************************************/
static int _f_setnameext ( const char * s, char * name, char * ext )
{
  uint32_t  len;
  uint32_t  extlen;
  uint32_t  name_idx;
  uint32_t  ext_idx;
  uint32_t  setext;
  uint32_t  only_dots;

 #if F_SHIFT_JIS_SUPPORT
  uint32_t  shjis_1st;
 #endif
  char      ch;

  extlen = 0u;
  setext = 1u;
 #if F_SHIFT_JIS_SUPPORT
  shjis_1st = 0u;
 #endif
  for ( len = 0u ; ; )
  {
    ch = s[len];
 #if F_SHIFT_JIS_SUPPORT
    if ( shjis_1st == 0u )
 #endif
    {
      if ( ch == 0 )
      {
        break;
      }

      if ( ( ch == '\\' ) || ( ch == '/' ) )
      {
        break;
      }

 #if F_SHIFT_JIS_SUPPORT
      if ( shjis_valid_1st( (uint8_t)ch ) )
      {
        shjis_1st = 1u;
      }

 #endif
    }

 #if F_SHIFT_JIS_SUPPORT
    else
    {
      /* we don't test if SHIFT_JIS code is valid, it's been done elsewhere */
      shjis_1st = 0u;
    }
 #endif

    len++;                      /* calculate len */
  }

  only_dots = 0u;
  if ( ( len != 0u ) && ( s[0] == '.' ) )
  {
    if ( len == 1u )
    {
      only_dots = 1u;
    }

    if ( s[1] == '.' )
    {
      only_dots = 1u;               /* 2 or more dots */
    }
  }

  if ( only_dots == 0u )
  {
    for ( name_idx = len ; name_idx > 0u ; name_idx-- )
    {
      if ( s[name_idx - 1u] == '.' )
      {
        extlen = len - name_idx + 1u;
        len = name_idx - 1u;
 #if F_SHIFT_JIS_SUPPORT
        shjis_1st = 0u;
 #endif

        for ( ext_idx = 0u ; ext_idx < F_MAXSEXT ; ext_idx++ )
        {
          if ( ext_idx < extlen - 1u )
          {
            ch = s[name_idx++];
 #if F_SHIFT_JIS_SUPPORT
            if ( shjis_1st == 0u )
            {
              if ( shjis_valid_1st( (uint8_t)ch ) )
              {
                shjis_1st = 1u;
              }
              else
              {
                ch = (char)_f_toupper( ch );
              }
            }
            else
            {
              shjis_1st = 0u;
            }

 #else      /* if F_SHIFT_JIS_SUPPORT */
            ch = (char)_f_toupper( ch );
 #endif     /* if F_SHIFT_JIS_SUPPORT */
            ext[ext_idx] = ch;
          }
          else
          {
            ext[ext_idx] = 32;
          }
        }

        setext = 0u;
        break;
      } /* if dot found */
    }   /* for name_idx = len .. 1 */
  }     /* if( only_dots == 0u ) */

  if ( setext )
  {
    for ( name_idx = 0u ; name_idx < F_MAXSEXT ; name_idx++ )
    {
      ext[name_idx] = 32;               /* fills extension with spaces */
    }
  }

 #if F_SHIFT_JIS_SUPPORT
  shjis_1st = 0u;
 #endif
  for ( name_idx = 0u ; name_idx < F_MAXSNAME ; name_idx++ )
  {
    if ( name_idx < len )
    {
      ch = s[name_idx];
 #if F_SHIFT_JIS_SUPPORT
      if ( shjis_1st == 0u )
      {
        if ( shjis_valid_1st( (uint8_t)ch ) )
        {
          shjis_1st = 1u;
        }
        else
        {
          ch = (char)_f_toupper( ch );
        }
      }
      else
      {
        shjis_1st = 0u;
      }

 #else /* if F_SHIFT_JIS_SUPPORT */
      ch = (char)_f_toupper( ch );
 #endif /* if F_SHIFT_JIS_SUPPORT */
      name[name_idx] = ch;
    }
    else
    {
      name[name_idx] = 32;
    }
  }

  return (int)( len + extlen );
} /* _f_setnameext */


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
static int _f_createfullname ( F_VOLUME * p_vi, F_NAME * p_fsname, char * p_buffer, uint32_t buffersize )
{
  uint32_t  i;
  int       ret;
  char      ch;

  ret = 0;

  /* adding drive letter */
  #if F_VOLNAME_SUPPORT
  if ( p_vi->a_volname[0] != 0 )
  {
    for ( i = 0u ; ( i < sizeof( p_vi->a_volname ) ) && ( ret == 0 ) ; i++ )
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
      p_buffer[0] = (char)( p_fsname->drivenum + 'A' );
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
    p_buffer[0] = (char)F_DRIVE_SEPARATOR;
    p_buffer[1] = (char)F_PATH_SEPARATOR;
    buffersize -= 2u;
    p_buffer = &p_buffer[2];
  }

  /* adding path */
  if ( ( ret == 0 ) && ( p_fsname->path[0] != 0 ) )
  {
    for ( i = 0u ; ( i < sizeof( p_fsname->path ) ) && ( ret == 0 ) ; i++ )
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
      p_buffer[0] = (char)F_PATH_SEPARATOR;
      p_buffer = &p_buffer[1];              /* p_buffer++ */
      buffersize--;
    }
  } /* if( !ret ) */

  /* adding name */
  if ( ret == 0 )
  {
    for ( i = 0u ; ( i < sizeof( p_fsname->filename ) ) && ( ret == 0 ) ; i++ )
    {
      ch = p_fsname->filename[i];
      if ( ( ch == 0 ) || ( ch == ' ' ) )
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

  /* adding ext*/
  if ( ( ret == 0 ) && ( p_fsname->fileext[0] != 0 ) && ( p_fsname->fileext[0] != ' ' ) )
  {
    if ( buffersize < 3u )
    {
      ret = 1;
    }
    else
    {
      p_buffer[0] = '.';
      p_buffer = &p_buffer[1];              /* p_buffer++ */
      buffersize--;

      for ( i = 0u ; ( i < sizeof( p_fsname->fileext ) ) && ( ret == 0 ) ; i++ )
      {
        ch = p_fsname->fileext[i];
        if ( ( ch == 0 ) || ( ch == ' ' ) )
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
          p_buffer = &p_buffer[1];          /* p_buffer++ */
          buffersize--;
        }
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
 * pc_name - volume name
 *
 * RETURNS
 *
 * drive number - on success
 * -1           - otherwise
 *
 ***************************************************************************/
static int _f_getdrv_by_name ( F_MULTI * p_fm, const char * pc_name )
{
  F_VOLUME * p_vi;
  uint32_t   idx;
  int        ret;
  char       ch;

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
        ch = p_vi->a_volname[idx];
        if ( ch != pc_name[idx++] )
        {
          ret = -1;
          break;
        }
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
     * already locked. It can cause deadlock. */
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
        ch = p_vi->a_volname[idx];
        if ( ch != pc_name[idx++] )
        {
          break;
        }
      }
      while ( ( ch != 0 ) && ( idx < FN_MAXPATHNAME ) );

      if ( ch == pc_name[idx - 1u] )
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
 * fm - multi structure pointer
 * name - combined name with drive,path,filename,extension used for source
 * fsname - where to fill this structure with separated drive,path,name,ext
 *
 * RETURNS
 *
 * 0 - if successful
 * other - if name contains invalid path or name
 *
 ***************************************************************************/
static int _f_setfsname ( F_MULTI * fm, const char * name, F_NAME * fsname )
{
  unsigned int  pathpos = 0;
  unsigned int  namepos = 0;
  unsigned int  a;

 #if F_SHIFT_JIS_SUPPORT
  uint32_t  shjis_1st;
 #endif

 #if F_VOLNAME_SUPPORT
  unsigned int  b;
 #endif
  int           drv;
  char          a_tmp[FN_MAXPATHNAME];
  char          ch;

  a_tmp[0] = 0;
 #if F_SHIFT_JIS_SUPPORT
  shjis_1st = 0u;
 #endif

  if ( !name[0] )
  {
    return 1;               /* no name */
  }

  for ( a = 0u ; a < ( FN_MAXPATHNAME - 1u ) ; a++ )
  {
    ch = name[a];
 #if F_SHIFT_JIS_SUPPORT
    if ( shjis_1st == 0u )
    {
      if ( ( ch == 0 ) || ( ch == F_DRIVE_SEPARATOR )
          || ( ch == '/' ) || ( ch == '\\' ) )
      {
        break;
      }

      if ( shjis_valid_1st( (uint8_t)ch ) )
      {
        shjis_1st = 1u;
      }
    }
    else
    {
      if ( !shjis_valid_2nd( (uint8_t)ch ) )
      {
        return 1;                       /* error: invalid SHIFT JIS code */
      }
      else
      {
        shjis_1st = 0u;
      }
    }

 #else /* if F_SHIFT_JIS_SUPPORT */
    if ( ( ch == 0 ) || ( ch == F_DRIVE_SEPARATOR )
        || ( ch == '/' ) || ( ch == '\\' ) )
    {
      break;
    }

 #endif /* if F_SHIFT_JIS_SUPPORT */
  }

  if ( ch == F_DRIVE_SEPARATOR )
  {
    switch ( a )
    {
      case 0u:

        /* no volume name or drive letter */
        return 1;

      case 1u:

        /* single-letter volume name */
        ch = (char)_f_toupper( name[0] );
        if ( ( ch >= 'A' ) && ( ch <= 'Z' ) )
        {
          fsname->drivenum = ch - 'A';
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
        for ( b = 0u ; b < a ; b++ )
        {
          a_tmp[b] = (char)_f_toupper( name[b] );
        }

        a_tmp[b] = 0;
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

    name = &name[a + 1u];                 /* name += ( a + 1u ) */
  } /* if( ch == F_DRIVE_SEPARATOR ) */
  else
  {
    /* no F_DRIVE_SEPARATOR found */
    drv = fn_getdrive( fm );
    if ( drv == -1 )
    {
      return 1;
    }

    fsname->drivenum = drv;
  } /* elif( ch == F_DRIVE_SEPARATOR ) */

  if ( ( name[0] != '/' ) && ( name[0] != '\\' ) )
  {
    if ( fn_getdcwd( fm, fsname->drivenum, fsname->path, FN_MAXPATHNAME ) )
    {
      return 1;                                                                /* error */
    }

    for ( pathpos = 0 ; fsname->path[pathpos] ; )
    {
      fsname->path[pathpos] = fsname->path[pathpos + 1];       /* remove starting dir separator */
      pathpos++;
    }

    pathpos--;
  }

  for ( ; ; )
  {
    ch = *name++;

 #if F_SHIFT_JIS_SUPPORT
    if ( shjis_1st == 0u )
 #endif
    {
      ch = (char)_f_toupper( ch );

      if ( !ch )
      {
        break;
      }

      if ( ( ch == '/' ) || ( ch == '\\' ) )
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

        for ( ; namepos ; )
        {
          if ( a_tmp[namepos - 1] != ' ' )
          {
            break;
          }

          namepos--;                /* remove end spaces */
        }

        for ( a = 0 ; a < namepos ; a++ )
        {
          if ( pathpos >= FN_MAXPATHNAME - 2 )
          {
            return 1;                                  /* path too long */
          }

          fsname->path[pathpos++] = a_tmp[a];
        }

        namepos = 0;
        continue;
      }

      if ( ( ch == ' ' ) && ( !namepos ) )
      {
        continue;                              /* remove start spaces */
      }

 #if F_SHIFT_JIS_SUPPORT
      if ( shjis_valid_1st( (uint8_t)ch ) )
      {
        shjis_1st = 1u;
      }

 #endif
    }   /* if( shjis_1st == 0u ) */

 #if F_SHIFT_JIS_SUPPORT
    else
    {
      if ( !shjis_valid_2nd( (uint8_t)ch ) )
      {
        return 1;                         /* error: invalid SHIFT JIS code */
      }
      else
      {
        shjis_1st = 0u;
      }
    }
 #endif /* if F_SHIFT_JIS_SUPPORT */

    if ( namepos >= ( sizeof( a_tmp ) - 2 ) )
    {
      return 1;                               /* name too long */
    }

    a_tmp[namepos++] = ch;
  } /* for ( ; ; ) */

  a_tmp[namepos] = 0;               /* terminates it */
  fsname->path[pathpos] = 0;        /* terminates it */

  for ( ; namepos ; )
  {
    if ( a_tmp[namepos - 1] != ' ' )
    {
      break;
    }

    a_tmp[namepos - 1] = 0;   /* remove end spaces */
    namepos--;
  }

  if ( !_f_setnameext( a_tmp, fsname->filename, fsname->fileext ) )
  {
    return 2;                                                         /* no name */
  }

  if ( fsname->filename[0] == ' ' )
  {
    return 1;                               /* cannot be */
  }

  return 0;
} /* _f_setfsname */


/****************************************************************************
 *
 * _f_findfile
 *
 * internal function to finding file in directory entry
 *
 * INPUTS
 *
 * vi - volumeinfo structure, where to find file
 * name - filename
 * ext - fileextension
 * pos - where to start searching, and contains current position
 * pde - store back the directory entry pointer
 *
 * RETURNS
 *
 * 0 - if file was not found
 * 1 - if file was found
 *
 ***************************************************************************/
static int _f_findfile ( F_VOLUME * vi, char * name, char * ext, F_POS * pos, F_DIRENTRY * * pde )
{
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
        unsigned int  b, ok;

        if ( !de->name[0] )
        {
          return 0;                          /* last entry, not found */
        }

        if ( de->name[0] == F_DELETED_CHAR )
        {
          continue;                                        /* deleted */
        }

        if ( de->attr & F_ATTR_VOLUME )
        {
          continue;
        }

        b = 0;
        ok = 1;

 #if F_SHIFT_JIS_SUPPORT
        if ( de->name[0] == F_ALT_DELETED_CHAR )
        {
          if ( name[0] != F_DELETED_CHAR )
          {
            continue;
          }

          b = 1;
        }

 #endif

        for ( ; b < sizeof( de->name ) ; b++ )
        {
          if ( de->name[b] != name[b] )
          {
            ok = 0;
            break;
          }
        }

        if ( !ok )
        {
          continue;
        }

        for ( b = 0, ok = 1 ; b < sizeof( de->ext ) ; b++ )
        {
          if ( de->ext[b] != ext[b] )
          {
            ok = 0;
            break;
          }
        }

        if ( ok )
        {
          if ( pde )
          {
            *pde = de;
          }

          return 1;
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
 * _f_cmp_wname
 *
 * function for checking a nem with wild card to original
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
static int _f_cmp_wname ( const char * wname, const char * name )
{
 #if F_SHIFT_JIS_SUPPORT
  uint32_t  shjis_1st;
 #endif
  char      ch;
  char      wch;

 #if F_SHIFT_JIS_SUPPORT
  shjis_1st = 0u;
 #endif

  for ( ; ; )
  {
 #if F_SHIFT_JIS_SUPPORT
    if ( shjis_1st == 0u )
    {
      wch = (char)_f_toupper( *wname );
      ch = (char)_f_toupper( *name );

      if ( shjis_valid_1st( (uint8_t)ch ) )
      {
        shjis_1st = 1u;
      }
    }
    else
    {
      wch = *wname;
      ch = *name;
      shjis_1st = 0u;
    }

 #else /* if F_SHIFT_JIS_SUPPORT */
    wch = (char)_f_toupper( *wname );
    ch = (char)_f_toupper( *name );
 #endif /* if F_SHIFT_JIS_SUPPORT */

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
      wch = (char)_f_toupper( *wname );
      wname++;
      if ( !wch )
      {
        return 1;
      }

      for ( ; ; )
      {
        ch = (char)_f_toupper( *name );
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
} /* _f_cmp_wname */


/****************************************************************************
 *
 * _f_to_string
 *
 * Convert 8+3 name to string
 *
 * INPUTS
 *
 * r - where to convert filename
 * name - 8 chars original name
 * ext - 3 chars original extension
 *
 ***************************************************************************/
static void _f_to_string ( char * r, char * name, char * ext )
{
  int  i, j;

  for ( i = j = 0 ; i < F_MAXSNAME && name[i] != ' ' ; r[j++] = name[i++] )
  {
  }

  r[j++] = '.';
  for ( i = 0 ; i < F_MAXSEXT && ext[i] != ' ' ; r[j++] = ext[i++] )
  {
  }

  r[j] = 0;
}


/****************************************************************************
 *
 * _fs_findfilewc
 *
 * internal function to finding file in directory entry with wild card
 *
 * INPUTS
 *
 * vi - volumeinfo structure, where to find file
 * name - filename
 * ext - fileextension
 * pos - where to start searching, and contains current position
 * pde - store back the directory entry pointer
 *
 * RETURNS
 *
 * 0 - if file was not found
 * 1 - if file was found
 *
 ***************************************************************************/
static int _f_findfilewc ( F_VOLUME * vi, char * name, char * ext, F_POS * pos, F_DIRENTRY * * pde )
{
  char  wname[F_MAXSNAME + F_MAXSEXT + 2];

  _f_to_string( wname, name, ext );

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
        if ( !de->name[0] )
        {
          return 0;                                              /* empty,last */
        }

        if ( de->name[0] == F_DELETED_CHAR )
        {
          continue;                                        /* deleted */
        }

        if ( de->attr & F_ATTR_VOLUME )
        {
          continue;
        }

        {
          char  oname[F_MAXSNAME + F_MAXSEXT + 2];
          _f_to_string( oname, (char *)( de->name ), (char *)( de->ext ) );

 #if F_SHIFT_JIS_SUPPORT
          if ( de->name[0] == F_ALT_DELETED_CHAR )
          {
            oname[0] = F_DELETED_CHAR;
          }

 #endif

          if ( _f_cmp_wname( wname, oname ) )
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
} /* _f_findfilewc */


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
 * i_maxlen - maximum length of *dest including the trailing zero
 *
 * RETURNS
 *
 * 0 - if filename was extracted properly
 * 1 - if filename didn't fit
 *
 ***************************************************************************/
static int _f_getfilename ( char * dest, char * name, char * ext, int i_maxlen )
{
  int  a, len;

  for ( len = a = F_MAXSNAME ; a ; a--, len-- )
  {
    if ( name[a - 1] != ' ' )
    {
      break;
    }
  }

  if ( len > i_maxlen - 1 )
  {
    return 1;
  }

  i_maxlen -= len;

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
    if ( len > i_maxlen - 2 )
    {
      *dest = 0;
      return 1;
    }

    *dest++ = '.';
  }

  for ( a = 0 ; a < len ; a++ )
  {
    *dest++ = *ext++;
  }

  *dest = 0; /* terminateit */
  return 0;
} /* _f_getfilename */


/****************************************************************************
 *
 * _f_findpath
 *
 * finding out if path is valid in F_NAME and
 * correct path info with absolute path (removes relatives)
 *
 * INPUTS
 *
 * vi - volumeinfo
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
  char       * path = fsname->path;
  char       * mpath = path;
  F_DIRENTRY * de;

  pos->cluster = 0u;
  _f_clustertopos( vi, 0, pos );

  for ( ; *path ; )
  {
    char  name[F_MAXSNAME];
    char  ext[F_MAXSEXT];

    int   len = _f_setnameext( path, name, ext );

    if ( ( pos->cluster == 0 ) && ( len == 1 ) && ( name[0] == '.' ) )
    {
      _f_clustertopos( vi, 0, pos );
    }
    else
    {
      if ( !_f_findfile( vi, name, ext, pos, &de ) )
      {
        return 0;
      }

      if ( !( de->attr & F_ATTR_DIR ) )
      {
        return 0;
      }

      _f_clustertopos( vi, _f_getdecluster( vi, de ), pos );
    }


    if ( name[0] == '.' )
    {
      if ( len == 1 )
      {
        path += len;

        if ( !( *path ) )
        {
          if ( mpath != fsname->path )
          {
            mpath--;                                  /* if we are now at the top */
          }

          break;
        }

        path++;
        continue;
      }

      if ( name[1] != '.' )
      {
        return 0;                       /* invalid name */
      }

      if ( len != 2 )
      {
        return 0;                 /* invalid name ! */
      }

      path += len;

      if ( mpath == fsname->path )
      {
        return 0;                              /* we are in the top */
      }

      mpath--;       /* no on separator */
      for ( ; ; )
      {
        if ( mpath == fsname->path )
        {
          break;                                /* we are now at the top */
        }

        mpath--;
        if ( *mpath == F_PATH_SEPARATOR )
        {
          mpath++;
          break;
        }
      }

      if ( !( *path ) )
      {
        if ( mpath != fsname->path )
        {
          mpath--;                                /* if we are now at the top */
        }

        break;
      }

      path++;
      continue;
    }
    else
    {
      if ( path == mpath )
      {                                 /* if no was dots just step */
        path += len;
        mpath += len;
      }
      else
      {
        int  a;
        for ( a = 0 ; a < len ; a++ )
        {
          *mpath++ = *path++;                            /* copy if in different pos */
        }
      }
    }

    if ( !( *path ) )
    {
      break;
    }

    path++;
    *mpath++ = F_PATH_SEPARATOR;   /* add separator */
  }

  *mpath = 0; /* terminate it */

  return 1;
} /* _f_findpath */


 #if F_VOLNAME_SUPPORT


/****************************************************************************
 *
 * fm_setvolname
 *
 * Set the name of a volume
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
int fn_setvolname ( F_MULTI * p_fm, int drivenum, const char * p_name )
{
  F_VOLUME * p_vi;
  int        ret, drv;
  uint32_t   len;
  char       a_tmp[FN_MAXPATHNAME];
  char       ch;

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
      a_tmp[len] = (char)_f_toupper( ch );
      if ( !ch )
      {
        break;
      }

      if ( ( ch == '?' ) || ( ch == '*' ) )
      {
        ret = F_ERR_INVALIDNAME;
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
    if ( _f_checknameinv( a_tmp, (int)( len - 1u ) ) )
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
    psp_memcpy( p_vi->a_volname, a_tmp, len + 1u );
  }

  return fn_setlasterror( p_fm, ret );
} /* fn_setvolname */


/****************************************************************************
 *
 * fm_getvolname
 *
 * Get the name of a volume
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
int fn_getvolname ( F_MULTI * p_fm, int drivenum, char * p_buffer, int maxlen )
{
  F_VOLUME * p_vi;
  uint32_t   i;
  int        ret;
  char       ch;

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
  F_VOLUME * vi;
  int        a;
  char     * cwd;
  int        ret;

 #if USE_TASK_SEPARATED_CWD && USE_MALLOC
  F_MULTI_VOLS * p_vols;
 #endif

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
 #endif /* elif USE_TASK_SEPARATED_CWD */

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
    vi->cwd[0] = 0;     /* remove cwd */
 #endif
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
    char  ch = cwd[a];
    buffer[a] = ch;
    if ( !ch )
    {
      break;
    }
  }

  buffer[a] = 0;      /* add terminator at the end */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_getdcwd */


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
  F_VOLUME * vi;
  int        a;
  char     * cwd;
  int        ret;

 #if USE_TASK_SEPARATED_CWD && USE_MALLOC
  F_MULTI_VOLS * p_vols;
 #endif
  int            drivenum = fn_getdrive( fm );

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
 #endif /* elif USE_TASK_SEPARATED_CWD */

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
    char  ch = cwd[a];
    buffer[a] = ch;
    if ( !ch )
    {
      break;
    }
  }

  buffer[a] = 0;      /* add terminator at the end */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_getcwd */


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
  F_VOLUME * vi;
  int        ret;

  if ( _f_setfsname( fm, filename, &find->findfsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                /* invalid name */
  }

  if ( _f_checkname( find->findfsname.filename, find->findfsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                                    /* invalid name, wildcard is ok */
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

  ret = fn_findnext( fm, find );
  return fn_setlasterror( fm, ret );
} /* fn_findfirst */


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

  if ( !_f_findfilewc( vi, find->findfsname.filename, find->findfsname.fileext, &find->pos, &de ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

 #if SAFEFAT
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
        if ( !_f_findfilewc( vi, find->findfsname.filename, find->findfsname.fileext, &find->pos, &de ) )
        {
          return fn_setlasterror( fm, F_ERR_NOTFOUND );
        }
      }
    }
  }
 #endif /* if SAFEFAT */

  for ( a = 0 ; a < F_MAXSNAME ; a++ )
  {
    find->name[a] = de->name[a];
  }

  for ( a = 0 ; a < F_MAXSEXT ; a++ )
  {
    find->ext[a] = de->ext[a];
  }

  _f_getfilename( find->filename, (char *)de->name, (char *)de->ext, sizeof( find->filename ) );

 #if F_SHIFT_JIS_SUPPORT
  if ( find->name[0] == F_ALT_DELETED_CHAR )
  {
    find->name[0] = F_DELETED_CHAR;
    find->filename[0] = F_DELETED_CHAR;
  }

 #endif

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
} /* fn_findnext */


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

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
  }

  ret = _f_getvolume( fm, fsname.drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  for ( len = 0 ; fsname.path[len] ; len++ )
  {
  }

  if ( len && ( ( fsname.filename[0] != 32 ) || ( fsname.fileext[0] != 32 ) ) )
  {
    fsname.path[len++] = F_PATH_SEPARATOR;
  }

  if ( _f_getfilename( fsname.path + len, fsname.filename, fsname.fileext, (int)( sizeof( fsname.path ) - len ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* pathname too long */
  }


  if ( !( _f_findpath( vi, &fsname, &pos ) ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  for ( a = 0 ; a < FN_MAXPATHNAME ; a++ )
  {
    vi->cwd[a] = fsname.path[a];                               /* safety uses of vi->cwd */
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_chdir */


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

 #if F_FILE_CHANGED_EVENT
  ST_FILE_CHANGED  fcold;
  ST_FILE_CHANGED  fcnew;
  char             fcvalid = 0;
 #endif

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                            /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                            /* invalid name */
  }

  if ( _f_setfsname( fm, newname, &fsnamenew ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                            /* invalid name */
  }

  if ( _f_checknamewc( fsnamenew.filename, fsnamenew.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                            /* invalid name */
  }

  if ( fsnamenew.drivenum != fsname.drivenum )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );                           /* can't move across volumes */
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

  if ( fsname.filename[0] == '.' )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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

  if ( fsnamenew.filename[0] == '.' )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( _f_findfile( vi, fsnamenew.filename, fsnamenew.fileext, &pos2, &de2 ) )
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

      p.cluster = 0u;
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

    /* create new entry */
    ret = _f_addentry( vi, &fsnamenew, &posdir2, &de2 );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );          /* couldnt be added */
    }

    (void)psp_memcpy( oldde.name, de2->name, 8 );        /* update name and ext */
    (void)psp_memcpy( oldde.ext, de2->ext, 3 );
    (void)psp_memcpy( (void *)de2, &oldde, sizeof( F_DIRENTRY ) ); /* restore all properties */

 #if NONSAFEFAT
    NONSAFEVOLUME
    {
      ret = _f_writedirsector( vi );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );            /* couldnt be written */
      }
    }
 #endif

 #if SAFEFAT
    SAFEVOLUME
    {
      ret = safe_writede( vi, posdir2.sector, (unsigned short)( posdir2.pos ), de2 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );            /* couldnt be written */
      }
    }
 #endif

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

      if ( _f_createfullname( vi, &fsname, fcold.filename, sizeof( fcold.filename ) ) )
      {
        fcvalid = 0;
      }

      fcnew.action = FACTION_RENAMED_NEW_NAME;
      fcnew.flags = FFLAGS_DIR_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
      fcnew.attr = oldde.attr;
      fcnew.ctime = _f_get16bitl( oldde.ctime );
      fcnew.cdate = _f_get16bitl( oldde.cdate );
      fcnew.filesize = _f_get32bitl( oldde.filesize );

      if ( _f_createfullname( vi, &fsnamenew, fcnew.filename, sizeof( fcnew.filename ) ) )
      {
        fcvalid = 0;
      }
    }

 #endif /* if F_FILE_CHANGED_EVENT */

    /* get old subdir to delete */
    ret = _f_getdirsector( vi, pos.sector );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    de->name[0] = F_DELETED_CHAR;     /* removes oldname */

 #if NONSAFEFAT
    NONSAFEVOLUME
    {
      ret = _f_writedirsector( vi );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
 #endif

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

    cluster = _f_getdecluster( vi, &oldde ); /* set .. to current */
    _f_clustertopos( vi, cluster, &posdir );

    /* get subdir content to set .. to point its parent */
    ret = _f_getdirsector( vi, posdir.sector );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    de = (F_DIRENTRY *)( vi->direntry + sizeof( F_DIRENTRY ) * 1 );

    if ( ( de->name[0] != '.' ) || ( de->name[1] != '.' ) )
    {
      return fn_setlasterror( fm, F_ERR_INVALIDDIR );
    }

    _f_setdecluster( vi, de, posdir2.cluster );

 #if NONSAFEFAT
    NONSAFEVOLUME
    {
      ret = _f_writedirsector( vi );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
 #endif

 #if SAFEFAT
    SAFEVOLUME
    {
      ret = safe_writede( vi, posdir.sector, 1, de );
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
  }
  else
  {
    if ( _f_checklocked( fsname.drivenum, &pos ) )
    {
      return fn_setlasterror( fm, F_ERR_LOCKED );
    }

    /* create new entry */
    ret = _f_addentry( vi, &fsnamenew, &posdir2, &de2 );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );          /* couldnt be added */
    }

    (void)psp_memcpy( oldde.name, de2->name, 8 );        /* update name and ext */
    (void)psp_memcpy( oldde.ext, de2->ext, 3 );
    (void)psp_memcpy( (void *)de2, &oldde, sizeof( F_DIRENTRY ) ); /* restore all properties */

 #if NONSAFEFAT
    NONSAFEVOLUME
    {
      ret = _f_writedirsector( vi );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );            /* couldnt be written */
      }
    }
 #endif

 #if SAFEFAT
    SAFEVOLUME
    {
      ret = safe_writede( vi, posdir2.sector, (unsigned short)( posdir2.pos ), de2 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );            /* couldnt be written */
      }
    }
 #endif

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

      if ( _f_createfullname( vi, &fsname, fcold.filename, sizeof( fcold.filename ) ) )
      {
        fcvalid = 0;
      }

      fcnew.action = FACTION_RENAMED_NEW_NAME;
      fcnew.flags = FFLAGS_FILE_NAME | FFLAGS_ATTRIBUTES | FFLAGS_SIZE | FFLAGS_LAST_WRITE;
      fcnew.attr = oldde.attr;
      fcnew.ctime = _f_get16bitl( oldde.ctime );
      fcnew.cdate = _f_get16bitl( oldde.cdate );
      fcnew.filesize = _f_get32bitl( oldde.filesize );

      if ( _f_createfullname( vi, &fsnamenew, fcnew.filename, sizeof( fcnew.filename ) ) )
      {
        fcvalid = 0;
      }
    }

 #endif /* if F_FILE_CHANGED_EVENT */

    /* get old directory entry to remove entry */
    ret = _f_getdirsector( vi, pos.sector );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    de->name[0] = F_DELETED_CHAR;     /* removes oldname */

 #if NONSAFEFAT
    NONSAFEVOLUME
    {
      ret = _f_writedirsector( vi );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }
 #endif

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
  }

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
} /* fn_move */


/****************************************************************************
 *
 * fn_rename
 *
 * rename file or directory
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
  F_NAME  fsname;
  W_CHAR  name_wp[FN_MAXPATHNAME];                      /* New name with path */
  int     len;
  int     a;
  int     ret;
  char    ch;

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
    ret = fn_move( fm, oldname, name_wp );
  }
  else
  {
    ret = fn_setlasterror( fm, ret );
  }

  return ret;
} /* fn_rename */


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

 #else /* if USE_MALLOC */


/****************************************************************************
 *
 * _f_getintfile
 *
 * allocate an internal file handler
 *
 * INPUTS
 *
 * p_vi - volume pointer (ignored in the !USE_MALLOC version of _f_getintfile)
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
  uintptr_t    a;
  FN_FILEINT * p_file;

  (void)p_vi;
  p_file = NULL;
  if ( !F_MUTEX_GET( &g_fatmutex ) )
  {
    for ( a = 0 ; a < (uintptr_t)F_MAXFILES ; a++ )
    {
      if ( p_filesystem->files[a].mode == FN_FILE_CLOSE )
      {
        p_file = &p_filesystem->files[a];
        (void)psp_memset( p_file, 0, sizeof( FN_FILEINT ) );
        p_file->file.reference = (void *)( ( p_filesystem->drvbldnum << F_MAXFILES_SHIFT ) + a );

        p_file->drivenum = (int)drivenum;       /* for avoiding accidental deletion when other volumes are deleted */
        p_file->mode = FN_FILE_LOCKED;          /* for avoiding reentrancy */

        break;
      }
    } /* for( 0 ... F_MAXFILES ) */

    (void)F_MUTEX_PUT( &g_fatmutex );
  } /* if ( !F_MUTEX_GET( &g_fatmutex ) ) */

  return p_file;
} /* _f_getintfile */

 #endif /* elif USE_MALLOC */


/****************************************************************************
 *
 * _f_addentry
 *
 * Add a new directory entry into driectory list
 *
 * INPUTS
 *
 * vi - volumeinfo
 * fs_name - filled structure what to add into directory list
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
  FN_FILEINT * p_file;
  int          ret;

  if ( !fsname->filename[0] )
  {
    return F_ERR_INVALIDNAME;
  }

  if ( fsname->filename[0] == '.' )
  {
    return F_ERR_INVALIDNAME;
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return ret;
    }
  }
 #endif

  while ( pos->cluster < F_CLUSTER_RESERVED )
  {
    for ( ; pos->sector < pos->sectorend ; pos->sector++ )
    {
      F_DIRENTRY * de = (F_DIRENTRY *)( vi->direntry + sizeof( F_DIRENTRY ) * pos->pos );

      ret = _f_getdirsector( vi, pos->sector );
      if ( ret )
      {
        return ret;
      }

      for ( ; pos->pos < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; de++, pos->pos++ )
      {
        if ( ( !de->name[0] ) || ( de->name[0] == F_DELETED_CHAR ) )
        {
          uint16_t  date, time;
          _f_initentry( de, fsname->filename, fsname->fileext );

          _f_getcurrenttimedate( &time, &date );
          _f_set16bitl( de->crtdate, date );         /* if there is realtime clock then creation date could be set from */
          _f_set16bitl( de->crttime, time );         /* if there is realtime clock then creation time could be set from */
          _f_set16bitl( de->lastaccessdate, date );  /* if there is realtime clock then creation date could be set from */

          if ( pde )
          {
            *pde = de;
          }

          return F_NO_ERROR;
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
        return F_ERR_NOMOREENTRY;          /* root directory, cannot continue */
      }
    }

    {
      unsigned long  cluster;

      ret = _f_getclustervalue( vi, pos->cluster, &cluster ); /* try to get next cluster */
      if ( ret )
      {
        return ret;
      }

      if ( cluster < F_CLUSTER_RESERVED )
      {
        _f_clustertopos( vi, cluster, pos );
      }
      else
      {
        ret = _f_alloccluster( vi, &cluster );      /* get a new one */
        if ( ret )
        {
          return ret;
        }

        if ( cluster < F_CLUSTER_RESERVED )
        {
          p_file = _f_lock_resfile();
          _f_clustertopos( vi, cluster, &p_file->pos );

          (void)psp_memset( (void *)( p_file->data ), 0, ( vi->bootrecord.bytes_per_sector ) );
          while ( p_file->pos.sector < p_file->pos.sectorend )
          {
            ret = _f_writesector( vi, p_file->data, p_file->pos.sector, 1 );
            if ( ret )
            {
              _f_invalidatedir( vi );
              _f_unlock_resfile( p_file );
              return ret;
            }

            p_file->pos.sector++;
          }

 #if NONSAFEFAT
          NONSAFEVOLUME
          {
            ret = _f_setclustervalue( vi, p_file->pos.cluster, F_CLUSTER_LAST );
          }
 #endif

 #if SAFEFAT
          SAFEVOLUME
          {
            ret = safe_setcluster( vi, p_file->pos.cluster, F_CLUSTER_LAST );
          }
 #endif
          if ( ret )
          {
            _f_unlock_resfile( p_file );
            return ret;
          }

 #if NONSAFEFAT
          NONSAFEVOLUME
          {
            ret = _f_setclustervalue( vi, pos->cluster, p_file->pos.cluster );
          }
 #endif

 #if SAFEFAT
          SAFEVOLUME
          {
            ret = safe_setcluster( vi, pos->cluster, p_file->pos.cluster );
          }
 #endif
          if ( ret )
          {
            _f_unlock_resfile( p_file );
            return ret;
          }

 #if NONSAFEFAT
          NONSAFEVOLUME
          {
            ret = _f_writefatsector( vi );
            if ( ret )
            {
              _f_unlock_resfile( p_file );
              return ret;
            }
          }
 #endif
          _f_clustertopos( vi, p_file->pos.cluster, pos );

          _f_unlock_resfile( p_file );
        }
        else
        {
          return F_ERR_NOMOREENTRY;
        }
      }
    }
  }

  return F_ERR_NOMOREENTRY;
} /* _f_addentry */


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
  FN_FILEINT   * f;
  F_POS          posdir;
  F_POS          pos;
  F_DIRENTRY   * de;
  F_NAME         fsname;
  F_VOLUME     * vi;
  unsigned long  cluster;
  unsigned int   a;
  int            ret;

 #if F_FILE_CHANGED_EVENT
  ST_FILE_CHANGED  fc;
 #endif

  if ( _f_setfsname( fm, dirname, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                     /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( fsname.filename[0] == '.' )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( _f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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

  de = (F_DIRENTRY *)( f->data );

  for ( a = 0 ; a < 2 ; a++, de++ )
  {
    (void)psp_memset( (void *)de, 0, sizeof( F_DIRENTRY ) );
  }

  while ( f->pos.sector < f->pos.sectorend )
  {
    ret = _f_writesector( vi, f->data, f->pos.sector, 1 );
    if ( ret )
    {
      _f_invalidatedir( vi );
      f->mode = FN_FILE_CLOSE;           /* release fileentry */
      return fn_setlasterror( fm, ret ); /* check if still working volume */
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

    f->mode = FN_FILE_CLOSE;   /* release fileentry */

    ret = _f_writefatsector( vi );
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

    ret = _f_writedirsector( vi ); /* writing  direntry */
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_setcluster( vi, f->pos.cluster, F_CLUSTER_LAST );
    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

    f->mode = FN_FILE_CLOSE;   /* release fileentry */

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
    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_mkdir */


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

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return -1;    /* invalid name */
  }

  if ( _f_getvolume( fm, fsname.drivenum, &vi ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDRIVE );
    return -1;     /* can't get the volume */
  }

  if ( !_f_findpath( vi, &fsname, &pos ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
    return -1;
  }

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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
} /* fn_filelength */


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
static FN_FILE * fn_open_sub ( F_MULTI * fm, const char * filename
                              , const char * mode, char safe, const F_POS * p_name_pos )
{
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  char         m_mode = FN_FILE_CLOSE;
  FN_FILEINT * f = 0;
  FN_FILEINT * fapp = 0;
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

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return 0;    /* invalid name */
  }

  if ( _f_getvolume( fm, fsname.drivenum, &vi ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDDRIVE );
    return 0;     /* cant open any */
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
  f->startcluster = 0;

 #if SAFEFAT

  /* reset CF name */
  f->s_name[0] = 0;
 #endif

  NONSAFEVOLUME
  {
    safe = 0;
  }

  if ( safe )
  {
    f->state |= F_FILE_ST_OPENEDSAFETY;
  }

  if ( fsname.filename[0] == '.' )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

 #if F_FILE_CHANGED_EVENT
  if ( _f_createfullname( vi, &fsname, f->filename, sizeof( f->filename ) ) )
  {
    fn_setlasterror_noret( fm, F_ERR_TOOLONGNAME );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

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

      if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &f->dirpos, &de ) )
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
          return 0;                /* locked for read */
        }
      }

      if ( !fapp )      /* there is no same file opened for append */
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
  #if NONSAFEFAT
          NONSAFEFILE( f )
          {
            ret = _f_writedirsector( vi );
          }
  #endif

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
          }
  #endif /* if SAFEFAT */
          if ( ret )
          {
            fn_setlasterror_noret( fm, ret );
            f->mode = FN_FILE_CLOSE; /* release fileentry */
            return 0;                /* Can't be updated */
          }
        }
      }

 #endif /* if F_UPDATELASTACCESSDATE */

      break;

    case FN_FILE_AP:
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

      if ( _f_findfile( vi, fsname.filename, fsname.fileext, &f->dirpos, &de ) )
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
              fn_setlasterror_noret( fm, ret );
              f->mode = FN_FILE_CLOSE;             /* release fileentry */
              return 0;
            }
          }
          else
          {
            f->pos.sector = 0;
            f->pos.sectorend = 0;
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

        de->attr |= F_ATTR_ARC;             /* set as archiv */

 #if NONSAFEFAT
        NONSAFEFILE( f )
        {
          ret = _f_writedirsector( vi );
        }
 #endif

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
        }
 #endif /* if SAFEFAT */
        if ( ret )
        {
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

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

      if ( _f_findfile( vi, fsname.filename, fsname.fileext, &f->pos, &de ) )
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
          de->filesize[0] = 0;                            /* reset size; */
          de->filesize[1] = 0;                            /* reset size; */
          de->filesize[2] = 0;                            /* reset size; */
          de->filesize[3] = 0;                            /* reset size; */

          de->clusterlo[0] = 0;                           /* no points anywhere */
          de->clusterlo[1] = 0;                           /* no points anywhere */
          de->clusterhi[0] = 0;                           /* no points anywhere */
          de->clusterhi[1] = 0;                           /* no points anywhere */

          de->attr |= F_ATTR_ARC;               /* set as archiv */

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
          ret = _f_removechainandcontent( vi, f->startcluster );
  #else
          ret = _f_removechain( vi, f->startcluster );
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

        de->attr |= F_ATTR_ARC;             /* set as archiv */

 #if NONSAFEFAT
        NONSAFEFILE( f )
        {
          ret = _f_writedirsector( vi );
        }
 #endif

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
        }
 #endif /* if SAFEFAT */
        if ( ret )
        {
          fn_setlasterror_noret( fm, ret );
          f->mode = FN_FILE_CLOSE;         /* release fileentry */
          return 0;
        }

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

  f->mode = m_mode; /*  set proper mode lock it  */

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return (FN_FILE *)( f->file.reference );
} /* fn_open_sub */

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

FN_FILE * fn_open_pos ( F_MULTI * fm, const char * filename, const char * mode, const F_POS * p_pos )
{
  return fn_open_sub( fm, filename, mode, 1, p_pos );
}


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
  F_POS        pos;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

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

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_settimedate */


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
  F_POS        pos;
  F_VOLUME   * vi;
  F_DIRENTRY * de;
  F_NAME       fsname;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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
} /* fn_gettimedate */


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

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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
} /* fn_stat */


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
  int          ret;
  F_POS        pos;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( fsname.filename[0] == '.' )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( !( _f_findpath( vi, &fsname, &pos ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    de->name[0] = F_DELETED_CHAR;   /* remove it */

    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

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
  } /* NONSAFEVOLUME */
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
  SAFEVOLUME
  {
    uint8_t  c_name0;


    /* we don't modify the original DIRENTRY yet, safe_docommands( )
     * will do this for us */
    c_name0 = de->name[0];
    de->name[0] = F_DELETED_CHAR;         /* remove the filename */
    ret = safe_writede( vi, pos.sector, (unsigned short)( pos.pos ), de );
    de->name[0] = c_name0;

    if ( !delcontent )
    {
      if ( !ret )
      {
        ret = safe_deletechain( vi, _f_getdecluster( vi, de ), 1, 0 );
      }
    }
    else
    {
  #if F_DELETE_CONTENT
      if ( !ret )
      {
        ret = safe_deletechain( vi, _f_getdecluster( vi, de ), 1, 1 );
      }

  #else
      return fn_setlasterror( fm, F_ERR_NOTAVAILABLE );
  #endif
    }

    if ( !ret )
    {
      ret = safe_ready( vi );
    }

    if ( !ret )
    {
      ret = safe_docommands( vi );
    }

    if ( ret )
    {
      safe_reset( vi );

      /* remove pending cmd bit */
      vi->safe.state &= ~S_SAFE_CMDPENDING;
      return fn_setlasterror( fm, ret );
    }
  } /* SAFEVOLUME */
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

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_delete */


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
  F_POS        pos;
  F_VOLUME   * vi;
  F_DIRENTRY * de;
  F_NAME       fsname;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  if ( attr )
  {
    *attr = de->attr;
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_getattr */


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
  F_POS        pos;
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  int          ret;

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                      /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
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

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif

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

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_setattr */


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
  int           ret;
  F_POS         pos;
  F_DIRENTRY  * de;
  F_NAME        fsname;
  F_VOLUME    * vi;
  FN_FILEINT  * f;
  unsigned int  a;

  if ( _f_setfsname( fm, dirname, &fsname ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                     /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );                                                  /* invalid name */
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

  if ( !( _f_findpath( vi, &fsname, &pos ) ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );
  }

  if ( fsname.filename[0] == '.' )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDNAME );
  }

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &pos, &de ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTFOUND );
  }

  if ( !( de->attr & F_ATTR_DIR ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDIR );                                     /* not a directory */
  }

  if ( de->attr & F_ATTR_READONLY )
  {
    return fn_setlasterror( fm, F_ERR_ACCESSDENIED );
  }

  f = _f_getintfile( vi, fsname.drivenum );
  if ( !f )
  {
    return fn_setlasterror( fm, F_ERR_NOMOREENTRY );
  }

  _f_clustertopos( vi, _f_getdecluster( vi, de ), &f->pos );

  /* check if directory is empty */
  for ( ; ; )
  {
    F_DIRENTRY * de2;
    ret = _f_getcurrsector( vi, f, NULL, 0 );

    if ( ret == F_ERR_EOF )
    {
      break;
    }

    if ( ret )
    {
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return fn_setlasterror( fm, ret );
    }

    de2 = (F_DIRENTRY *)( f->data );

    for ( a = 0 ; a < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; a++, de2++ )
    {
      char  ch = de2->name[0];
      if ( !ch )
      {
        break;
      }

      if ( ch == F_DELETED_CHAR )
      {
        continue;
      }

      if ( ch == '.' )
      {
        continue;
      }

      f->mode = FN_FILE_CLOSE;                      /* release fileentry */
      return fn_setlasterror( fm, F_ERR_NOTEMPTY ); /* something is there */
    }

    f->pos.sector++;
  }

  f->mode = FN_FILE_CLOSE; /* release fileentry */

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

  de->name[0] = F_DELETED_CHAR;

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = _f_removechain( vi, _f_getdecluster( vi, de ) );

  #if FATCACHE_ENABLE
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = _f_fatcache_flush( vi );
  #endif

    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
  SAFEVOLUME
  {
    ret = safe_writede( vi, pos.sector, (unsigned short)( pos.pos ), de );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_deletechain( vi, _f_getdecluster( vi, de ), 1, 0 );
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
    fc.ctime = _f_get16bitl( de->ctime );
    fc.cdate = _f_get16bitl( de->cdate );
    fc.filesize = _f_get32bitl( de->filesize );

    if ( !_f_createfullname( vi, &fsname, fc.filename, sizeof( fc.filename ) ) )
    {
      f_filechangedevent( &fc );
    }
  }

 #endif /* if F_FILE_CHANGED_EVENT */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_rmdir */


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
  char       tmplabel[11];
  long       a;
  F_VOLUME * vi;
  F_POS      pos;
  int        ret;

  if ( !len )
  {
    return fn_setlasterror( fm, F_NO_ERROR );         /* how to store volume name? */
  }

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  pos.cluster = 0u;
  _f_clustertopos( vi, 0, &pos );
  (void)psp_memcpy( tmplabel, vi->bootrecord.volume_name, 11 );

  while ( pos.cluster < F_CLUSTER_RESERVED )
  {
    for ( ; pos.sector < pos.sectorend ; pos.sector++ )
    {
      F_DIRENTRY * de = (F_DIRENTRY *)( vi->direntry );

      ret = _f_getdirsector( vi, pos.sector );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

      for ( pos.pos = 0 ; pos.pos < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; de++, pos.pos++ )
      {
        if ( !de->name[0] )
        {
          goto vege;                                                 /* empty, last */
        }

        if ( de->name[0] == F_DELETED_CHAR )
        {
          continue;                                        /* deleted */
        }

        if ( de->attr == F_ATTR_VOLUME )
        {
          (void)psp_memcpy( tmplabel, de->name, 8 );
          (void)psp_memcpy( tmplabel + 8, de->ext, 3 );
          goto vege;
        }
      }
    }

    if ( !pos.cluster )
    {
      if ( vi->mediatype == F_FAT32_MEDIA )
      {
        pos.cluster = vi->bootrecord.rootcluster;
      }
      else
      {
        goto vege;
      }
    }

    {
      unsigned long  nextcluster;
      if ( _f_getclustervalue( vi, pos.cluster, &nextcluster ) )
      {
        goto vege;
      }

      if ( nextcluster >= F_CLUSTER_RESERVED )
      {
        goto vege;
      }

      _f_clustertopos( vi, nextcluster, &pos );
    }
  }

vege:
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
  F_NAME       fsname;
  int          ret;
  char         tmplabel[11];
  int          a, b;
  F_VOLUME   * vi;
  F_POS        pos;
  F_DIRENTRY * de;

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  pos.cluster = 0u;
  _f_clustertopos( vi, 0, &pos );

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

  while ( pos.cluster < F_CLUSTER_RESERVED )
  {
    for ( ; pos.sector < pos.sectorend ; pos.sector++ )
    {
      de = (F_DIRENTRY *)( vi->direntry );

      ret = _f_getdirsector( vi, pos.sector );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

      for ( pos.pos = 0 ; pos.pos < ( vi->bootrecord.bytes_per_sector ) / sizeof( F_DIRENTRY ) ; de++, pos.pos++ )
      {
        if ( !de->name[0] )
        {
          goto vege;                                                 /* empty */
        }

        if ( de->name[0] == F_DELETED_CHAR )
        {
          continue;                                        /* deleted */
        }

        if ( de->attr == F_ATTR_VOLUME )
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

          (void)psp_memcpy( (void *)( de->name ), (void *)tmplabel, 8 );
          (void)psp_memcpy( (void *)( de->ext ), (void *)( tmplabel + 8 ), 3 );

 #if NONSAFEFAT
          NONSAFEVOLUME
          {
            ret = _f_writedirsector( vi );
          }
 #endif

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
          }
 #endif   /* if SAFEFAT */
          return fn_setlasterror( fm, ret );
        }
      }
    }

    if ( !pos.cluster )
    {
      if ( vi->mediatype == F_FAT32_MEDIA )
      {
        pos.cluster = vi->bootrecord.rootcluster;
      }
      else
      {
        break;
      }
    }

    {
      unsigned long  nextcluster;
      if ( _f_getclustervalue( vi, pos.cluster, &nextcluster ) )
      {
        break;
      }

      if ( nextcluster >= F_CLUSTER_RESERVED )
      {
        break;
      }

      _f_clustertopos( vi, nextcluster, &pos );
    }
  }

vege:
  _f_clustertopos( vi, 0, &pos );

  fsname.drivenum = drivenum;
  (void)psp_memcpy( fsname.filename, (void *)tmplabel, F_MAXSNAME );
  (void)psp_memcpy( fsname.fileext, (void *)( tmplabel + F_MAXSNAME ), F_MAXSEXT );

  if ( _f_addentry( vi, &fsname, &pos, &de ) )
  {
    return fn_setlasterror( fm, F_ERR_NOMOREENTRY );                                      /* couldnt be added */
  }

  de->attr = F_ATTR_VOLUME;

 #if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_writedirsector( vi );
  }
 #endif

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
  F_DIRENTRY * de;
  F_NAME       fsname;
  F_VOLUME   * vi;
  char         m_mode = FN_FILE_WRP;
  FN_FILEINT * f = 0;
  int          ret;

  if ( length == 0 )
  {
    /* setlasterror is called in all path in fn_open */
    return fn_open( fm, filename, "w+" );
  }

  if ( _f_setfsname( fm, filename, &fsname ) )
  {
    fn_setlasterror_noret( fm, F_ERR_INVALIDNAME );
    return 0;     /* invalid name */
  }

  if ( _f_checknamewc( fsname.filename, fsname.fileext ) )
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
    /* set file safe opened state */
    f->state |= F_FILE_ST_OPENEDSAFETY;
  }
 #endif

  if ( fsname.filename[0] == '.' )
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

  if ( !_f_findfile( vi, fsname.filename, fsname.fileext, &f->dirpos, &de ) )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTFOUND );
    f->mode = FN_FILE_CLOSE;   /* release fileentry */
    return 0;
  }

 #if F_FILE_CHANGED_EVENT
  if ( _f_createfullname( vi, &fsname, f->filename, sizeof( f->filename ) ) )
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
    fn_setlasterror_noret( fm, F_ERR_INVALIDDIR );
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
      /* write zeros function removed wrdatacache pos area */
 #if SAFEFAT
      SAFEFILE( f )
      {
        cf_remove( vi, f->s_name );
      }
 #endif
      fn_setlasterror_noret( fm, ret );
      f->mode = FN_FILE_CLOSE;     /* release fileentry */
      return 0;
    }
  }

  f->mode = m_mode; /*  lock it  */

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return (FN_FILE *)( f->file.reference );
} /* fn_truncate */


/****************************************************************************
 *
 * end of fat.c
 *
 ***************************************************************************/

#endif  /*  !LFN_ENABLE  */


