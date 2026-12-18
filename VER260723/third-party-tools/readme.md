# Third-Party Tools

## WCHISPStudio

WCHISPStudio is the official programming tool for the CH32X035 microcontroller used on this board. It is provided by the chip maker, not included in this repository. Download the installer from the manufacturer's site:

- Download page: https://wch-ic.com/downloads/category/30.html

If the official link changes, search for the tool on the manufacturer's website.

## How to flash the firmware

![BOOT button location](../photos/dptoipad-pro-ver260723-picture7.jpg)

1. Install WCHISPStudio from the download page above and open it.
2. Select the chip model `CH32X035`, choose the USB interface, then load the firmware file `dptoipad-pro-hw260723-sw260813.hex` from `code-firmware/`.
3. **Hold down the BOOT button (SW2, see picture above), then connect USB power.** The chip will enter download (ISP) mode.
4. The tool detects the chip; click Download to erase, write and verify.
5. If the chip is still not detected, pull pin PC17 (the USB D+ / UDP pin) high to VCC while powering on, then release it. On an evaluation board, follow the download steps in the board's own manual.
