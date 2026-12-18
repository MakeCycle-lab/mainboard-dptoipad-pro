# Third-Party Tools

## WCHISPStudio

WCHISPStudio is the official programming tool for the CH32X035 microcontroller used on this board. It is provided by the chip maker, not included in this repository. Download the installer from the manufacturer's site:

- Download page: https://wch-ic.com/downloads/category/30.html

If the official link changes, search for the tool on the manufacturer's website.

## How to flash the firmware

1. Install WCHISPStudio from the download page above and open it.
2. Select the chip model `CH32X035`, choose the USB interface, then load the firmware file `dptoipad-pro-hw260723-sw260813.hex` from `code-firmware/`.
3. Connect the board's USB-C port to the PC. The tool should detect the chip; click Download to erase, write and verify.
4. If the tool does not find the chip on a custom board: pull pin PC17 (the USB D+ / UDP pin) high to VCC while powering on, then release it — the chip will enter ISP mode. On an evaluation board, follow the download steps in the board's own manual.
