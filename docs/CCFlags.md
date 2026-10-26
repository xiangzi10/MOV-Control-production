## Conditional Compile (cc) Flags
(C)onditional (C)ompile flags are used to produce different output files based on flag values which are set in individual project settings.  
  
### Global cc flags
- BOOT_LOADABLE:  
  - If defined then the start of application in flash is set to 0x08020000.  Boot application resides at 0x08000000 in flash.  
  - If not defined then the start of application in flash is set to 0x08000000 which writes the application over the bootloader flash area.  
  - This cc flag is set in the release version of the sys(tem) library project.  
  - This cc flag is NOT set in the debug version of the sys(tem) library project.  
- DEMO_SOFTWARE:  
  - If defined, a demo version of the current software is created.  A low level 300Hz up timer is created that is used to create fake temperature values that mimic a fryer vat heating up and regulating at set point.  On gas fryers the "blower on" signal is set after 10 seconds to advance the ignition sequence even if there is no blower to turn on.  All outputs are kept off.  Blower on time is tracked by request time vs actual output on time.  Put "DEMO" in startup messages to indicate Demo software version.  
  - No demo projects have been set up yet for MOV.  If created, a def123456.c file should also be generated based on the customer's products but with the product times reduced to 10-20 seconds per cook.  Demo def files also turn off features that would produce errors on a vat that is at room temperature (but being tricked to be at set point).  
- DEBUG_VOLUME:  
  - If defined, volume on control is set to 3.  
  - If not defined, volume on control is set to default (usually 8).  
  - Added to all debug builds to keep control volume down in open office.  
- DEBUG_:  
  - Sets up for debugging of some hcc functions.  Also, changes some hcc variables to globals for viewing in debug watch windows.  
  - This is a cc flag that can be defined in debug projects.  
  - Do not confuse this cc flag with reserved flags like DEBUG or Microsoft's _DEBUG cc flag.  
  - There are no current projects defining this CC flag.  
- USE_FULL_ASSERT:  
  - Use parameter checking for the standard peripheral library.  
  - Functions created to support this:  
    - assert_failed - range checks values passed to functions in standard peripheral library.  
    - vApplicationStackOverflowHook - returns the task whose stack has overflowed.  
- MAX_SYS_TIMERS:  If nonzero then general purpose system timer is created that anyone can use.  Globally set to 1 for MOV project not customer specific.  
- PROD_ABBREV_NUM_CHARS:  Set to 3 in MyDefs.h.  Product abbreviation length.  The product abbreviation is a field of max 3 or 4 characters.  Setting to 3 decreases product record sizes.  Globally set to 3 for MOV project not customer specific.  

### Customer cc flags  
- DICOS:  
  - controller_id_text8 set to "DCS MOV ".  Overrides "GVE" in this particular case.  
  - Prod programming is two separate groups: Prod Prog (Level1) and Prod Comp (Level2) per the def. file.  
- McDONALDS_MOV:  
  - Only 2 alarms are available for McDonalds.  All other customers can use 3 alarms.  
    - Different product struct is used for McDonalds vs. all other customers.  
  - User Polish menu disabled.  
  - "skip skim" feature disabled.  
  - Alarm auto cancel feature disabled.  
  - User polish feature disabled.  
  - Prod programming is two separate groups: Prod Prog (Level1) and Prod Comp (Level2) per the def. file.  
  - Default polish time is 5 minutes (15 minutes for all other customers).  
  - End-of-cook display text is "PULL" in English ("DONE" for all other customers).  
  - controller_id_text8 set to "McD MOV ".  
- KFC_MOV:  
  - Ready range for KFC is setpoint-2 to setpoint+10.  Every other customer uses setpoint-5 to setpoint+50.  
  - KFC does not block cook starts during a low temperature condition.  See NOTE.  
  - "LOW TEMP" display is overridden with actual vat temperature display.  
  - "LOW TEMP" text messages are not built into project since they are no longer used.  
  - Prod programming is two separate groups: Prod Prog (Level1) and Prod Comp (Level2) per the def. file.  
  - controller_id_text8 set to "KFC MOV ".  
_NOTE: All other customers block a cook start (with a bad key sound) when in low temperature, unless the vat was ok to cook within the last 10 seconds (LOW_TMP_COOK_OK_SECS)._  
- POPEYES_CHINA:  
  - controller_id_text8 set to "POP MOV ".  
  - Has all access to product programming modes per the def file.  
- GVE:  
  - "RDY " is displayed for ready when timer idle.  
  - Buttons that have products assigned light up their LEDs.  
  - controller_id_text8 set to "        ".  
  - Product Programming has all access to product programming modes per the def file.  
  - The READY CHECK feature will be built into the code and ready range check can then be enabled/disabled.  

### Feature cc flags

- LOW_TMP_LOCKOUT_FEATURE:  Build in the low temperature lockout feature, which can then be enabled or disabled at run time through the system misc option (misc_LOW_TMP_LOCKOUT).  
  - Disabled:  The temperature check is skipped and a cook can be started at any temperature.  
  - Enabled:  A cook start is rejected (with a bad key sound) when the vat is in a low temperature condition and has not been ok to cook for more than 10 seconds (LOW_TMP_COOK_OK_SECS).  If the vat dropped into low temperature within the last 10 seconds, the cook is still allowed.  
    - The "seconds since ok to cook" counter (per vat, updated at 1 Hz) behaves as follows:  
      - Set to the max value (0xFF) when the vat set point changes or a cold start is in progress.  
      - Reset to 0 when a cold start is not in progress and vat temperature is greater than or equal to set point - 15 (NORMAL_OK_TMP_RANGE).  
      - Incremented each second when a cold start is not in progress and vat temperature is less than set point - 15.  It saturates at 0xFF and is never decremented.  
- COOK_INTERVALS_SUPPORTED:  Multi-stage product cook profile feature.  
- COOK_QUANTITY_ENABLED:  If feature is built into project then user will be prompted for a product quantity when starting a cook cycle if that product has the feature enabled by setting PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED bit in product_flags.  
- PROD_REC_NUM_ALARMS:  Set to 2 in MyDefs.h for McDonalds.  All other customers set value to 3.  

### Deprecated cc flags

- GEN_MKT:  General Market Flag that was left over in .cproject file.  Most likey replaced by cc flag GVE.  
- HAS_SCK_COMMS:  Fast / Kitchen Brains (Smart Commercial Kitchen) communication protocol that is no longer supported on this project.  
- McDONALDS:  This flag was in the code base and the code read as if the default polish time was set to 5 minutes for McDonalds.  The problem was this cc flag was never set in the project set up.  This caused the default polish time to be set to 15 minutes.  This was wrong.  Also, this flag was used to display "PULL" at the end of a cook cycle for McDonalds.  Since never set in the project the other choice of "DONE" was displayed at the end of a cook cycle.  This cc flag has been eliminated and replaced with the correct cc flag:  McDONALDS_MOV.  

### Release Output Generation - using cc flags.

- Dicos:  
  - CC Flags used:  DICOS, GVE.  
- General Market (GenMkt):  
  - CC Flags used:  GVE, LOW_TMP_LOCKOUT_FEATURE.  
- KFC China:  
  - CC Flags used:  KFC_MOV, COOK_QUANTITY_ENABLED.  
- McD China:  
  - CC Flags used:  McDONALDS_MOV.  
- Popeyes China:  
  - CC Flags used:  POPEYES_CHINA, COOK_INTERVALS_SUPPORTED.  

### Debug Output Generation - using cc flags.

- Debug Dicos: (Not created yet.)  
  - CC Flags used:  DEBUG_VOLUME, DICOS, GVE.  
- Debug General Market:  
  - CC Flags used:  DEBUG_VOLUME, GVE, LOW_TMP_LOCKOUT_FEATURE.  
- Debug KFC China:  
  - CC Flags used:  COOK_QUANTITY_ENABLED, DEBUG_VOLUME, KFC_MOV.  
- Debug McDonald's MOV:  
  - CC Flags used:  DEBUG_VOLUME, McDONALDS_MOV.  
- Debug Popeyes China:  
  - CC Flags used:  COOK_INTERVALS_SUPPORTED, DEBUG_VOLUME, POPEYES_CHINA.  