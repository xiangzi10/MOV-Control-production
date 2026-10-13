## Conditional Compile (cc) Flags
(C)onditional (C)ompile flags are used to produce different output files based on flag values which are set in individual project settings.  
  
### Global cc flags
- BOOT_LOADABLE:  
-- If defined then the start of application in flash is set to 0x08020000.  Boot application resides at 0x08000000 in flash.    
-- If not defined then the start of application in flash is set to 0x08000000 which writes the application over the bootloader flash area.  
- DEMO_SOFTWARE:  
-- If defined, a demo version of the current software is created.  A low level 300Hz up timer is created that is used to create fake temperature values that mimic a fryer vat heating up and regulating at set point.  On gas fryers the "blower on" signal is set after 10 seconds to advance the ignition sequence even if there is no blower to turn on.  All outputs are kept off.  Blower on time is tracked by request time vs actual output on time.  Put "DEMO" in startup messages to indicate Demo software version.  
- DEBUG_VOLUME:
-- If defined, volume on control is set to 3.  
-- If not defined, volume on control is set to default (usually 8).  
- DEBUG_:
-- Sets up for debugging of some hcc functions.  Also, changes some hcc variables to globals for viewing in debug watch windows.  
- USE_FULL_ASSERT:  
-- Use parameter checking for the standard peripheral library.  
-- Functions created to support this:  
--- assert_failed - range checks values passed to functions in standard peripheral library.
--- vApplicationStackOverflowHook - returns the task whose stack has overflowed.
- MAX_SYS_TIMERS:  If nonzero then general purpose system timer is created that anyone can use.  Globally set to 1 for MOV project not customer specific.
- PROD_ABBREV_NUM_CHARS:  Set to 3 in MyDefs.h.  Product abbreviation length.  The product abbreviation is a field of max 3 or 4 characters.  Setting to 3 decreases product record sizes.  Globally set to 3 for MOV project not customer specific.

### Customer cc flags  
- DICOS:  
-- controller_id_text8 set to "DCS MOV ".  
-- Prod programming is two separate groups: Prod Prog (Level1) and Prod Comp (Level2) per the def. file.  
- McDONALDS_MOV:  
-- Only 2 alarms are available for McDonalds.  All other customers can use 3 alarms.  
--- Different product struct is used for McDonalds vs. all other customers.  
-- User Polish menu disabled.  
-- "skip skim" feature disabled.  
-- Alarm auto cancel feature disabled.  
-- User polish feature disabled.  
-- Prod programming is two separate groups: Prod Prog (Level1) and Prod Comp (Level2) per the def. file.  
-- Default polish time is 5 minutes (15 minutes for all other customers).  
-- End-of-cook display text is "PULL" in English ("DONE" for all other customers).  
-- controller_id_text8 set to "McD MOV ".  
- KFC_MOV:  
-- Ready range for KFC is setpoint-2 to setpoint+10.  Every other customer uses setpoint-5 to setpoint+50.  
-- KFC does not block cook starts during a low temperature condition. All other customers block a cook start (with a bad key sound) when in low temperature, unless the vat was ok to cook within the last 10 seconds (LOW_TMP_COOK_OK_SECS).  
-- "LOW TEMP" display is overridden with actual vat temperature display.  
-- "LOW TEMP" text messages are not built into project since they are no longer used.  
-- Prod programming is two separate groups: Prod Prog (Level1) and Prod Comp (Level2) per the def. file.  
-- controller_id_text8 set to "KFC MOV ".  
- POPEYES_CHINA:  
-- controller_id_text8 set to "POP MOV ".  
-- Has all access to product programming modes per the def file.  
- GVE:  
-- "RDY " is displayed for ready when timer idle.  
-- Buttons that have product's assigned light up their LEDs.  
-- controller_id_text8 set to "        ".  
-- Product Programming has all access to product programming modes per the def file.  
-- The READY CHECK feature will be built into the code and ready range check can then be enabled/disabled.  

### Feature cc flags

- READY_CHECK_FEATURE:  Build in the Ready Check feature that looks for ready range if enabled before allowing a cook.  Ready range is a temperature range around the product's setpoint where the fryer is considered "READY" to cook.  The temperature range can be a global or customer specific range.  
- COOK_INTERVALS_SUPPORTED:  Multi-stage product cook profile feature.  
- COOK_QUANTITY_ENABLED:  If feature is built into project then user will be prompted for a product quantity when starting a cook cycle if that product has the feature enabled by setting PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED bit in product_flags.  
- PROD_REC_NUM_ALARMS:  Set to 2 in MyDefs.h for McDonalds.  All other customers set value to 3.  

### Deprecated cc flags

- HAS_SCK_COMMS:  Fast / Kitchen Brains (Smart Commercial Kitchen) communication protocol that is no longer supported on this project.  

### Release - Customer cc flags.

#### sys library builds

