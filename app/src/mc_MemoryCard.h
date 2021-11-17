/* *********************************************************************** */
/*                                                                         */
/*                     c r _ C o m R e c o r d e r. H                      */
/*                                                                         */
/*  This file defines the routines and variables that captures output      */
/*  normally sent to RS-232 communications and instead writes it to        */
/*  an MMC flash memory card                                               */
/*                                                                         */
/* *********************************************************************** */

#define FILE_cr_ComRecorder_H


// #pragma  memory=dataseg(mc_MemoryCard_Ram)

// *********************************************************************************************************
// ************************  H I G H   L E V E L   A C C E S S   V A R I A B L E S  ************************
// *********************************************************************************************************

//  m c _ m e m o r y _ c a r d _ p r e s e n t _ y n
//  Indicates whether card was present (communicating) last time we checked.
//  This variable used to log message when card lost or card restored.

extern uint8_t  mc_memory_card_present_yn;       


//  "Request 'present' check":  When MMC is Idle (no data to write), we normally send a 
//  heartbeat command every 30 seconds, just to test to see if the MMC is still there and
//  communicative.  Otherwise, we wouldn't know card was gone until we started trying
//  to write data to it.  This variable let's us request a heartbeat test at any time,
//  rather than waiting up to 30 seconds for the automatic check.  This variable is
//  useful in MFG mode tests of the MMC, or for any MMC status display, etc.
//  NOTE: This is really only effective is MMC state is Idle.  This flag is reset by
//  the state machine when the "heartbeat" state is activated.
extern uint8_t  mc_req_present_check;


//  m c _ r e q _ s h u t d o w n _ y n
//  Routines like pwr up, pwr down, etc., can request an orderly shutdown (flush file buffers) of the 
//  ComRecorder system.  They should then wait until they see mmc_dos_state == DOS_SHUTDOWN.
extern uint8_t  mc_req_shutdown_yn;



// =====================  M M C   C h i p   R d / W r   A c c e s s  ====================
//  The following variables are used to interface with an MMC flash memory card, for 
//  long-term datalogging.  In general, datalogging data that can be sent out the RS-232
//  interface can alternately be sent to the attached MMC flash memory card.
//
//  The MMC card has a serial (SPI) access scheme, but we are connected to it via the 
//  normal SCI (serial com) data lines and a couple of digital I/O's (our normal 
//  "communications" connector).  We operate the TXD and RXD lines as general I/O pins,
//  and have to "bit bang" the data and clock outputs.  (IE the MMC is not connected
//  to our normal SPI interface, so we have to clock everything manually in or out.)

extern uint8_t  mmc_state;

extern uint16_t  mmc_substate;      //  Use WORD size substate, to extend our "waiting for reply" counts

#define  MMC_INIT                      0     //  Initial start-up

#define  MMC_STARTUP                   1
#define  MMC_STARTUP_80_CLKS           2
#define  MMC_STARTUP_CMD0              3
#define  MMC_STARTUP_CMD1              4
#define  MMC_STARTUP_BLOCKLEN          5

#define  MMC_IDLE                      6

#define  MMC_HEARTBEAT                 7

#define  MMC_ABANDON_THEN_RETRY        8

#define  MMC_RD_SECTOR                 9
#define  MMC_RD_RESP                   10
#define  MMC_RD_DATA_TOKEN             11
#define  MMC_RD_RCV_DATA               12

#define  MMC_WR_SECTOR                 13
#define  MMC_WR_RESP                   14
#define  MMC_WR_SEND_DATA              15
#define  MMC_WR_DATA_TOKEN             16
#define  MMC_WR_WAIT_BUSY              17

#define  MMC_ERR_HANDLER               18    //  If problem with comm sequence, come here and re-start


//  m m c _ r e q 
//  Routines can basically request "read sector" or "write sector".  A sector is 512 bytes.
//  "Reads" retrieve the data from the specified sector of the MMC card and put it into the mmc_buf[] array.
//  "Writes" copy the data in the mmc_buf[] array and write it into the specified sector of the MMC card.
//
//  When requested operation is complete or failed, mmc_req will stay in that state for caller to recognize it.
//  The caller should then return the mmc_req to "Idle".  However, a safety mechanism will return mmc_req to
//  "idle" if the caller fails to do so in a certain amount of time.
extern uint8_t     mmc_req;

#define  MMCR_INITIALIZING    0         //  MMC state machine not yet ready for read/write request

#define  MMCR_READY           1         //  MMC state machine is idle, ready for read or write request

#define  MMCR_REQ_RD_SECTOR   2         //  Ask MMC state machine to read the specified sector
#define  MMCR_RD_COMPLETE     3         //  State machine sets to "complete" when read operation is done
#define  MMCR_RD_FAILED       4         //  State machine sets to "failed" if something went wrong
 
#define  MMCR_REQ_WR_SECTOR   5         //  Ask MMC state machine to read the specified sector
#define  MMCR_WR_COMPLETE     6         //  State machine sets to "complete" when write operation is done
#define  MMCR_WR_FAILED       7         //  State machine sets to "failed" if something went wrong 

 
extern uint32_t  mmc_req_sector;   // Note: WORD size variable could accomodate sectors up to 32MB(?)
                                        //  if device was formatted with 1 or 2 sectors per cluster

extern uint8_t  mmc_retry_cnt;   //  Counts number of times we attempt a read or write before giving up
                              //  (IE if the card is removed, we will try 3 times or so, then go to init)



//  m c _ d o s _ s t a t e ,   s u b s t a t e
//  These "dos" (disk operating system) variables are used when reading and writing 
//  to/from the memory card.

extern uint8_t  mc_dos_state;

extern uint8_t  mc_dos_substate;

#define DOS_INIT               0

#define DOS_WAIT_MMC_RDY       1
#define DOS_OPEN_VOLUME        2
#define DOS_OPEN_FILE          3
#define DOS_APPEND_FILE        4
#define DOS_CREATE_FILE        5
#define DOS_LOGGING            6
#define DOS_WRITING_DATA       7
#define DOS_BEGIN_NEXT_SECTOR  8
#define DOS_UPD_DIR            9
#define DOS_UPD_FAT           10 

#define DOS_SHUTDOWN          11




//  ----------  D O S   D i s k   A c c e s s   D a t a   S t r u c t u r e s  ----------


//  The MMC memory cards are formatted like removable disk drives, having a "master boot record" (with
//  partition table) always in sector 0, and a "volume boot record", FAT, and Root Directory for each
//  partition.  "Sectors" are the basic block of data that can be read from or written to the mmc, 
//  and are always 512 bytes long.  Storage space is allocated to a file in groups of sectors called 
//  "Clusters".
//
//  This software assumes the MMC memory card has already been formatted (in a PC) with a FAT16 file system,
//  and only works with the first (primary) partition.
//
//  This software has the following limitations:
//        - only works with files in the first partition
//        - only uses DOS 8.3 file names (no LFN long file names)
//        - only uses files in the Root Directory (no subdirectories)
//        - allocates storage space by locating the next empty sector in the FAT 
//             (i.e. does not look at deleted files and reuse those sectors)



//  * *  N O T E  * *    All numeric values in these data structures are in LITTLE ENDIAN (intel) format!
//  For a "word" size entry, the first byte is the low byte, the second byte is the high byte.
//  For a "long" entry, the first byte is the lowest, the next is 2nd lowest, etc., the fourth is highest byte.

//  P a r t i t i o n   T a b l e   E n t r y  (in the Master Boot Record)
typedef struct
     {
     char           boot_indictor;           //  00 = inactive  $80 = active
     char           start_head;              //  head number for start of partition
     uint16_t           start_cyl_sector;        //  cylinder and sector for start of partition
     char           type;                    //  type of partition ($04 = FAT16 <=32MB partition; $06 = FAT16 > 32MB)
     char           end_head;                //  end of partition head number
     uint16_t           end_cyl_sector;          //  end of partition cyclinder and sector
     uint32_t  vbr_sector;              //  number of sectors from MBR to VBR for this partition
     uint32_t  tot_sectors;             //  number of sectors in the partition
     } partn_type;

//  M a s t e r   B o o t   R e c o r d
typedef struct
     {
     char           exe_code[446];      //  Executable boot code
     partn_type     partn[4];           //  Partition entries (4 x 16 bytes each)
     char           exe_marker[2];      //  $55 $AA signature indicates executable boot record
     } mbr_type;

//  Here's what we want from the Master Boot Record (Assuming drive is formatted in FAT16 format):
//  - Volume boot record stored at sector "mbr.partn[0].vbr_sector" (we ONLY work with first partition)


//  V o l u m e   B o o t   R e c o r d
typedef struct
     {
     char           jmp_code[3];        //  Executable Jump instruction to executable code at $3E
     char           oem_name[8];        //  i.e. "mswin4.1" if formatted by Windows98
     uint16_t           bytes_per_sector;   //  Number of bytes in a sector -- WE REQUIRE 512 BYTES/SECTOR!
     uint8_t           sectors_per_cluster;//  Number of sectors in a cluster (allocation unit)
     uint16_t           reserved_sectors;   //  Should be just 1 -- the sector holding the Vol Boot Record
     uint8_t           num_of_fats;        //  How many copies of the FAT are maintained? (expect 2)
     uint16_t           num_of_root_entries;//  Number of 32-byte entries in the root directory
     uint16_t           tot_sectors_a;      //  If < 32MB: Number of sectors in this volume (partition); else 0;
     uint8_t           media_descriptor;   //  $F8 for hard disks,  $F0 for floppies
     uint16_t           sectors_per_fat;    //  Number of sectors for each copy of the FAT table
     uint16_t           sectors_per_track;  //
     uint16_t           num_of_heads;       //
     uint32_t  hidden_sectors;     //  Number of sectors *before* this partition (i.e. MBR + unused)
     uint32_t  tot_sectors_b;      //  If > 32MB: Number of sectors in this volume (partition); else 0;
     uint8_t           drive_num;          //  Logical drive number of this partition (00 floppy  80 hard disk)
     uint8_t           nt_reserved;        //  
     uint8_t           extended_signature; //  "$29" indicates items below are present
     uint32_t  serial_num;         //  Serial number of this partition (automatic, based on date/time formatted)
     char           vol_name[11];       //  Volume label for this partition (but need vol label in root to see it)
     char           fat_name[8];        //  Should be "FAT16   "
     char           exe_code[448];      //  Executable boot code
     char           exe_marker[2];      //  $55 $AA signature indicates executable boot record
     } vbr_type;

//  Here's what we want from the Volume Boot Record (Assuming drive is formatted in FAT16 format):
//  - sectors per cluster is "vbr.sectors_per_cluster"
//  - sectors per fat is "vbr.sectors_per_fat"
//  - first sector of first FAT is vbr start sector + vbr.reserved_sectors;
//  - first sector if Directory is FAT start sector + (vbr.sectors_per_fat * vbr.num_of_fats);
//  - first sector for data storage is Directory start sector + (vbr.num_of_root_entries / 16);
//       (assuming 512 bytes per sector, and 32-byte dir entries, we have 512/32 = 16 entries per sector)



//  d i r e c t o r y   e n t r i e s
//  This structure describes the entries in the file directory table (root directory).
//  Each entry is 32 bytes long.  An $E5 in the first character of the name indicates the file is erased.
//  A $00 in the first character of the name indicates the directory entry is empty and is the last
//  entry in the list.
//  NOTE: We only work with simple "DOS" directory entries -- Long File Name (LFN) entries are NOT supported.
typedef struct
     {
     char      filename[11];       //  ASCII, pad with blanks -- Including Extension in the last 3 chars
     char      attribute;          //  should be 0 for the files we do
     // ------
     uint8_t      nt_reserved;        //  Reserved for Windows NT -- always 0
     uint8_t      create_time_ms;     //  Created time, milliseconds
     uint16_t      create_time;        //  Little endian -- (seconds since midnight) div 2
     uint16_t      create_date;        //  Little endian -- days since Jan 1, 1980
     uint16_t      access_date;        //  Little endian -- days since Jan 1, 1980
     uint16_t      extended_attribute; //  Reserved for OS/2 -- always 0
     // ------
     uint16_t      time;               //  Little endian -- (seconds since midnight) div 2
     uint16_t      date;               //  Little endian -- days since Jan 1, 1980
     uint16_t      start_cluster;      //  Little endian -- first cluster that belongs to this file
     int32_t      length;             //  Little endian -- total number of bytes in this file
     } dir_type;



//  m m c _ b u f
//  This RAM buffer is used to hold read/write data for the MMC memory card.
//  This buffer is a linear data block, and is *not* a circular buffer.
//  NOTE: We always read and write block of 512 bytes, which is a "sector".  The extra 2 bytes are
//  to accomodate the CRC bytes received from or sent to the MMC card, which we receive into or send 
//  from the buffer, just like the data bytes.

extern union
     {
     char           data[514];               //  512 bytes data, plus 2 more to hold CRC for xfer to MMC
     uint16_t       fat_entry[256];          //  256 FAT16 table entries, at 2 bytes each
     dir_type       dir_entry[16];           //  16 directory entries, at 32 bytes each
     mbr_type       mbr;                     //  Master Boot Record (sector 0)
     vbr_type       vbr;                     //  Volume (parition) Boot Record
     } mmc_buf;
     

//  m m c _ b u f _ p t r 
//  This pointer always points to where the *next* character should be placed into the mmc_buf[],
//  or where the next character should be retrieved from when copying data out of the mmc_buf[] buffer.
extern char    *mmc_buf_ptr;



//  V o l u m e   ( d i s k )   v a r i a b l e s
//  This information comes from the Volume Boot Record.  The "Volume" is essentially the "disk drive" we are
//  working with.  (One MMC memory card could actually be formatted with several drives, or volumes, on it.)

//  NOTE: The "vol" sectors below are WORD size variables (rather than LONG) because we know they will be small
//  numbers due to the limitations described above (i.e. first partition only, etc.)

//  These come from the Master Boot Record (MBR)
extern uint16_t  mc_vol_vbr_sector;         //  Sector of the Volume Boot Record for the first partition
extern uint8_t  mc_vol_partn_type;         //  expect $06 for FAT16, visible partition

//  These come from the Volume Boot Record (VBR)
extern uint8_t  mc_vol_sectors_per_cluster;     //  How many sectors are in each cluster?
extern uint8_t  mc_vol_sectors_per_cluster_shl; //  "Shift Left" factor equiv to multiplying by "sectors per cluster"

extern uint16_t  mc_vol_reserved_sectors;
extern uint16_t  mc_vol_sectors_per_fat;
extern uint16_t  mc_vol_num_of_root_entries;

//  Note: we can use WORDs for these sector numbers be cause we know they are smaller numbers
extern uint16_t  mc_vol_fat_start_sector;   //  What sector holds the start of the FAT table?
extern uint16_t  mc_vol_dir_start_sector;   //  What sector holds the start of the DIRECTORY table?
extern uint16_t  mc_vol_data_start_sector;  //  First sector used for DATA, which is always Cluster #2

extern uint16_t  mc_vol_last_data_cluster;  //  Number of last CLUSTER available for data...

extern uint8_t  mc_vol_fat_type[8];        //  Text description of FAT type: FAT16, etc.


//  As we parse the file directory table looking for the file we want to open, we keep track of the
//  highest observed "start cluster" for all of the file directory entries.  If it turns out we need
//  to create a new file, we can start looking for available sectors somewhere past the highest start
//  cluster we saw in use.  This can save a lot of looking through the FAT tables, as there are 244
//  sectors worth of FAT information.
//  (disabled...) extern uint16_t  mc_vol_highest_start_cluster;

//  f i l e   v a r i a b l e s
//  These variables are associated with the presently open "file", indicating what disk sector we are
//  writing, file name, directory location, etc.

extern char  mc_file_filename[11];      //  ASCII chars, padded with blanks, extension in last 3 chars

//  Files are named "F1-YYMMx.CSV", for example.  These variables make it
//  easier and more efficient to detect when we need to automatically start
//  a new file when the control is running 24 hours a day.
extern uint8_t  mc_file_filename_year;
extern uint8_t  mc_file_filename_month;
extern uint8_t  mc_file_filename_sub;

extern uint32_t  mc_file_length;   //  Length of the file

extern uint16_t  mc_file_dir_sector;        //  What sector holds the directory entry for this file (*)
extern dir_type * mc_file_dir_entry_ptr;     //  Points to directory entry for this file, within indicated sector.

extern uint16_t  mc_file_data_cluster;      //  Clusters are the allocated units in the FAT (File Allocation Table)
extern uint32_t  mc_file_data_sector;       //  What sector are we currently writing to

// (*)Note: Because we only handle files in the root directory, we can use a WORD for the dir sector instead of long

extern char* mc_mmc_buf_ptr;            //  Points to next data byte in the mmc_buffer for logging data/text

//  A u t o S a v e
//  The "unsaved data" flag indicates we have data in the mmc_buf.data[] array that has not yet been written
//  out to the MMC memory card.  The "autosave timer" is used to limit our exposure for losing data.  When
//  new data is placed into the mmc buffer, the autosave timer is started at a 10 second countdown.  If the
//  data has not been written to the mmc card by the time the counter reaches 0, then the autosave feature
//  automatically causes the data to be flushed out to the card, even if the sector isn't full yet.
//  This timer times the "oldest" unsaved data in the buffer -- it is not reloaded to 10 each time new data
//  is put into the buffer.  Consequently, an unexpected power outage or card removal should never result
//  in the loss of more than 10 seconds worth of data.
extern uint8_t  mc_unsaved_data;
extern uint8_t  mc_autosave_tmr_16hz;      //  Auto-save feature for partial buffers -- flush to card after X seconds


//  M i s c e l l a n e o u s
extern uint32_t mc_old_sector;
extern uint16_t  mc_old_cluster;            //  Cluster number
extern uint16_t  mc_old_cluster_fat_sector; //  Sector holding the FAT entry for old_cluster

extern uint32_t mc_new_sector;
extern uint16_t  mc_new_cluster;            //  New cluster number
extern uint16_t  mc_new_cluster_fat_sector; //  Sector holding the FAT entry for new_cluster



// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */




// #pragma function=banked

void mc_do_300hz_mmc_activity( void );

void mc_pu_init0_memory_card_interface( void );

void mc_activate_memory_card_interface( void );

void mc_deactivate_memory_card_interface( void );

void mc_show_memory_card_status( void );

void mc_run_memory_card_interface( void );



/*  end of file  */


