# MOV  
This project houses the MOV open fryer control.  

# Build environment  
This project was built using the following tools:  

- TrueStudio for ARM 7.1.0, 7.1.2, 8.1.0.  
- The latest and recommended IDE is TrueStudio for STM32 9.2.0.  

# Boot loader support  
- The binary created by the build (app.bin) is loaded into MetaData Embedder program.  
- The MetaData Embedder program creates an *.hpf file used by the HP boot loader.  

# Software Part Number(s) Supported.  
- 167110:  PROGRAM-MOV CONTROL.  (McDonald's version)    
- 170696:  PROGRAM-KFC MOV.  
- 173904:  PROGRAM-GM MVE.  
- 175234:  PROGRAM-DICOS MVE.  
- 187180:  PROGRAM-POPEYES GVE.

# Software Part Number(s) Obsoleted.
- 171886:  This software was developed by contractor's in China.  It has 
been replaced with the GM software (173904).  Last version was C.    

# Conditional Compile (cc) Flags
(C)onditional (C)ompile flags are used to produce different output files based on flag values which are set in individual project settings.  

[Conditional Compile Document](docs/CCFlags.md)  

# Recent Changes  
- 11/02/2026:  SRL 2.12:  Added new Special Programming steps to Report.  Added conditional compile options to Report code area.  
- 10/29/2026:  SRL 2.11:  Fixed Review Usage Menu Navigation Bug on password step.  
- 10/28/2026:  SRL 2.10:  Low Temperature Lockout feature with conditional compile support added.  
  - Gives software ability to disable the feature, previously was always enabled.  
  - KFC has its own conditional compile flag that always skipped temperature check on cook start attempt.
- 04/09/2026:  Cook interval feature with conditional compile support added.
- 12/16/2024:  Added ready indicator when control is ready to cook. 
- 08/20/2024:  Added functionality to import/export setpoints via USB.
- 11/17/2023:  Our Star Team repository had a later version of the code than BitBucket.  Those changes  
were merged with the BitBucket version to bring the code base up to date.  
