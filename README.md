# A8PicoCart (UnoCart on a Raspberry Pi Pico clone)

The A8PicoCart is a multi-cart for the Atari 8-bit (XL/XE) which you can make at home with only basic soldering skills.
It is based on my earlier UnoCart design but uses a very inexpensive Raspberry Pi Pico clone (£2-3) for an easy build.

When plugged into a PC by USB it becomes a Mass Storage device allowing ROM/CAR/XEX & ATR files to be copied to the cartridge.
When plugged into an Atari these files are shown on the menu and the device will either emulate the selected cartridge type or
act as a XEX file launcher. It also has (very) limited support for ATR files allowing you to do some programming and save your
work to an ATR file.

This page contains everything you need to build the project - firmware to flash to your purple Pico clone, Kicad PCB design files to make a PCB and 3d print files for a nice case. The source code for everything is also here. There is also a manual detailing the full capabilities of the cartridge.

If you build an A8PicoCart consider donating to help fund this and my future projects:

<a href="https://www.paypal.com/donate/?hosted_button_id=L92YLK2PJH4Z2" target="_blank"><img src="./images/githubbutton_pp.svg" height="30px"/></a>

<img src="./images/800xl.jpg" alt="Cased A8PicoCart in a 800xl" width="600">
<img src="./images/menu.jpg" alt="A8PicoCart Menu" width="600">

## Quick Start

Get yourself a purple Raspberry Pi Pico clone (see [this thread](https://forums.raspberrypi.com/viewtopic.php?t=337976) for details) and order a PCB using the KiCad board files provided. You have a choice of two PCB designs - the XE design is for use uncased, with the Pico on the top surface. The XL/XE version is desgined to be mounted in a case (though can be used uncased too) with the Pico on the bottom/back surface. Once you have the Pico clone and PCB, solder the pico as pictured below, depending on your PCB version. Program the firmware onto the device by pressing BOOTSEL on the board and connecting to USB on a PC and drag the firmware (UF2 file) onto the device. It should then remount as A8-PICOCART so you can copy Atari CAR & XEX files to it. Unmount, then plug into your Atari and play! Optionally solder a reset button to reset back to the menu.

**Note**: this project does not work with the official green RPi Pico board. Although the official board has the same
number of physical pins (and will therefore fit in the PCB) - the actual pin functions are different and attempting to use
it may damage the Pico and/or your Atari. The purple clones are cheaper and have a greater number of usuable GPIO pins - 
this is required for the cartridge port emulation to work.

**Warning**: always disconnect from PC/USB before plugging into your Atari or you will damage your Atari and/or PC. This warning mainly
applies to the XE/uncased version of the PCB. The newest version of the XL/XE board makes it physically impossible to connect USB when the
cartridge is inserted in an Atari.

<img src="./images/pcbs2.jpg" alt="Purple Pico mounted on the PCBs" width="600">
<img src="./images/USB_mode.png" alt="USB Mass Storage mode" width="600">

## Inserting the cartridge

Depending on which PCB you choose the Pico clone may be mounted on the front or back of the PCB. When you insert
the cartridge in the Atari make sure the "S..A" side of the cartridge edge (NOT the "1..15" side) is facing upwards (XE) or towards you (XL).

## SpartaDOS X with a piggyback cartridge

To use a 64 KiB (CAR type 11) or 128 KiB (CAR type 43) SpartaDOS X cartridge
with a standard 2, 4, 8, or 16 KiB cartridge (CAR types 57, 58, 1, and 2),
a 16 KiB OSS cartridge (CAR type 3, 15 or 45), an 8 KiB OSS cartridge (type 44),
or a 32 KiB Williams cartridge
(CAR type 22), copy both `.CAR` files into the same directory on the A8PicoCart.
64 KiB Williams, Express, and Diamond cartridges (types 8, 9, and 10) work
with 64 KiB SDX. The combined buffer is 160 KiB, so 128 KiB piggyback images
do not fit either primary.
XEGS 32 KiB (type 12) works with either primary; XEGS 64 KiB (type 13) requires
64 KiB SDX, as does Bounty Bob 40 KiB (type 18).
MegaCart 16 and 32 KiB (types 26 and 27) work with either primary.
MegaCart 64 KiB (type 28) requires 64 KiB SDX.
Switchable XEGS 32 KiB (type 33) works with either primary; switchable XEGS
64 KiB (type 34) requires 64 KiB SDX.
Turbosoft 64 KiB (type 50) requires 64 KiB SDX.
Two 64 KiB SDX images (type 11) fit, but both decode `$D5Ex`, so the handoff
also disables the secondary ROM; it cannot be booted this way.
Phoenix 8 KiB (type 39) and Blizzard 16 and 4 KiB (types 40 and 46) also fit
either primary, but any `$D5xx` access, including the SDX handoff, disables
their ROM until reset.
Use ASCII 8.3 filenames (FAT short names such as `MAC65~1.CAR` also work).
Both CAR headers must have valid checksums.
For SpartaDOS X 4.51, wrap `SDX451_sdx128.rom` as a type 43 CAR file
and give it a short name such as `SDX451.CAR`.

In that directory, create a plain text file such as `SDXMAC.SDX` with two lines,
in this order:

```text
SDX451.CAR
MAC65.CAR
```

Select `SDXMAC.SDX` in the A8PicoCart menu. At the SpartaDOS X prompt, type `CAR`
to enter MAC/65; type `DOS` at the MAC/65 prompt to return. Use an external SIO
drive for disk access: the A8PicoCart's built-in ATR mode is a separate launch
mode. The SDX and OSS `.CAR` files can also be selected individually from the menu.

## Purple Pico clones

The firmware is designed for the Purple Pico clones with USB C connector and 16Megs of flash and a single button (BOOTSEL).
I've received these devices with two different types of SPI flash chips - Winbond and (slower) Z-bit. The firmware has been tested with both types.

The project defines a custom board with a higher value for PICO_FLASH_SPI_CLKDIV so it supports the slower Z-bit flash.

Be aware that it's possible you might get one with another type of flash memory chip that has not been tested.

## Reset button

You can solder a push button to the cartridge to get back to the menu and avoid wear on your Atari power switch.
When you reset the cartridge the Atari will crash - just push reset on the Atari itself to get back to the menu.

The button used is a 6x6mm thru-hole tactile momentary switch. If you are going to print a case, then 9mm+ height is suitable.
When you solder the button to the PCB - make sure the lower two holes in the PCB are bridged only when the button is pressed.

It works simply by pulling the RUN pin on the pico clone to ground to reset.

## 3D print files

The STL files can be used to print a 3 part (front, back and logo) cartridge shell. The 2-tone logo is achieved by
changing the filament at the correct z-position when printing a8pico_logo.stl. You'll also need two M3 15mm screws.

<img src="./images/3d_print_case_v2.jpg" alt="Cased A8PicoCart" width="480">
<img src="./images/3d_print_case_v2_end.jpg" alt="Cased A8PicoCart" width="480">

## Changelog

* 7 Oct 2023 - Add new PCB & case design files to make it impossible to insert USB when plugged into Atari. Add support for Microcart (CAR type 52) cartridges. Updated manual.
* 29 Oct 2023 - Adds 3 new cartridge types (thanks to ascrnet)

## Credits

* Design, hardware and firmware by Robin Edwards (electrotrains at atariage)
* XEX loader and OS modifications by Jonathan Halliday (flashjazzcat at atariage)
* Altirra LLE OS used with permision from Avery Lee (phaeron at atariage)

