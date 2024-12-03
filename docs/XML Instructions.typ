#set page(
	paper: "us-letter",
	header: grid(
		columns: (1fr, 1fr),
		align(left)[ 
			#image("images/HPLogo.jpg", height: 50%) 
		],
		align(right)[
		MOV XML Instructions
	],
	),
	numbering: "1",
)


#align(center, text(17pt)[
	MOV XML Instructions
])

#align(center)[
	Trey Eustache (#link("mailto:teustache@hennypenny.com"))
]
#align(center)[
]

#align(center)[
	03 December 2024
]

= Introduction
The MOV Control has recently been updated, adding the ability to read and write setpoints from a USB
located on the back of control. This is done through an XML file that the control can generate. The 
XML file is protected against corruption using a Cyclic Redundancy Check (CRC) checksum. If the checksum 
in the file doesn't match what the control calculates it to be, the setpoints will not be saved.

This change has been included to assist our vendors with loading setpoints onto customer fryers quickly
and accurately. Once one fryer has been set up, the setpoints can be downloaded onto a USB and used to 
program the remaining fryers. This mitigates the risk of human error when inputting setpoints and reduces 
the man-hours required to deliver and install the fryer.

= Control Legend
#image("images/MOVControl.png", width: 80%)
- 2 & 5. Yes/Confirm buttons
- 3 & 6. No/Cancel buttons
- 11 & 14. Filter/Left & Right buttons
- 12. TEMP/Up button
- 13. INFO/Down button


= Writing setpoints
== Requirements
- Screwdriver
- USB Flash Drive
 - 8-64Gb
 - USB 2.0, 3.0, or 3.1

== Instructions
+ Remove the control assembly from the fryer, leaving all connections intact.
+ Insert the USB into the control.
+ Press the two `FILTER` keys at the same time. This will take you to HP Info Mode.
+ Press `Down` (`INFO`) or `Up` (`TEMP`) buttons to navigate the menus until you reach USB Support.
+ Use the right or left `FILTER` keys to navigate the USB Support Menu until the control displays
	"WRITE SETPOINTS TO USB".
+ Press either Confirm (1) buttons to write the setpoints.
+ Remove the USB and place the control back on the fryer.

= Reading setpoints
== Requirements
- Screwdriver
- USB Flash Drive
 - 8-64Gb
 - USB 2.0, 3.0, or 3.1
 - MOV XML file with setpoints loaded on the USB.

== Instructions
+ Remove the control assembly from the fryer, leaving all connections intact.
+ Insert the USB with the XML file into the control.
+ Press the two `FILTER` keys at the same time. This will take you to HP Info Mode.
+ Press `Down` (`INFO`) or `Up` (`TEMP`) buttons to navigate the menus until you reach USB Support.
+ Use the right or left `FILTER` keys to navigate the USB Support Menu until the control displays
	"READ SETPOINTS FROM USB".
+ Press either Confirm (1) buttons to read the setpoints.
+ Remove the USB and place the control back on the fryer.

== Modifing XML files
If you modify an XML file that was generated on a fryer, the checksum will need to be recalculated. In 
order to generate the required checksum, place the modified XML file onto a USB stick and follow the 
instructions above through step 4. When you are in the USB Support Menu, press and hold the `0` key to 
calculate and display the correct checksum. Remove the USB and replace the checksum in the XML file with 
the correct one that was displayed.