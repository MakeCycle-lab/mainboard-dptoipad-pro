# DPTOIPAD-PRO-260723 Mainboard: How It Works and How to Use It

## Chapter 1: The Basics — From DP to a General-Purpose Mainboard

### 1.1 DP and eDP: Same Family

DisplayPort (DP for short) is a display standard made by VESA. It is the connector you use to plug a computer's graphics card into an external monitor. Here is what a DP connector looks like.

![DP connector](photos/dptoipad-pro-ver260723-picture1.jpg)

eDP (Embedded DisplayPort) is a version of DP for screens that are built into a device — laptops, tablets, all-in-one PCs, and many iPads. Here is what an iPad connector looks like.

![iPad display connector](photos/dptoipad-pro-ver260723-picture2.jpg)

The two share the same core protocol. What a DP source sends is a "DP data stream", and what an eDP screen receives is also a "DP data stream". At the protocol level they are the same thing.

- Same way of packing data: DP 1.x and eDP both use 8b/10b encoding. Video pixels are packed into small packets and sent one after another. The clock is hidden inside the data, so there is no separate clock wire.
- Same three building blocks: a main link (carries video), an AUX channel (carries control messages), and HPD (a signal meaning "a screen is connected").
- Same startup steps: when power comes on, the source and the screen talk over AUX, find out what each side can do, and practise the connection (called link training). Video starts only after that is stable.

### 1.2 The Differences Are Only in Two Places

- The connectors and pin layouts are different. The computer side uses a standard 20-pin DP connector; the screen side uses whatever shape and pinout the screen maker chose.
- The electrical details are different: the AUX bias and signal strength, how HPD is handled, and how the screen is powered and backlit.

This means you can often make a small board that plugs into the DP connector and lights a specific screen, with no protocol chip at all:

1. Take the four high-speed LANE pairs, AUX± and HPD from the DP connector, pass them through AC-coupling capacitors, and route them ("remap" them) to the matching pins on the screen's FPC connector. This is pure wiring — the signal itself is not changed in any way.
2. Give the screen the right logic power, bring it up in the right order, and read the screen's HPD signal, then pass it through (or forward it) to the DP connector's HPD pin.
3. Give the screen's backlight circuit its power and dimming signal.

![DP to eDP connection](photos/dptoipad-pro-ver260723-picture3-en.jpg)

Note: a normal eDP screen needs 100nF AC-coupling capacitors on the AUX lines. The iPad screens used in this project already have those capacitors built into the LCD module, so this mainboard does not add any. If you connect this board to a different eDP screen, you may need to place the capacitors on the adapter board.

### 1.3 From "One Board per Screen" to "Split It Up"

Turning an iPad screen into a useful monitor takes more than display: you also need audio, touch, speakers and so on. That means a microcontroller for button reading and power management, power-on protection, backlight control, audio decoding and amplification, USB expansion, and other circuits working together. One board has to bring all of that together.

But if every screen needed its own complete board with power, backlight, touch, audio and amplifier, you would have to redesign the whole thing each time the screen connector changed. In reality, screens differ mainly in three places: the display connector (FPC pinout and shape), the backlight connector (drive method, voltage and current), and the touch connector (controller board and cable). Everything else — power, the straight-through display signals, HID dimming, USB expansion, audio decoding and amplification — is the same for any screen. That "same for any screen" part is what this mainboard does.

So the board was split in two:

- The common parts live on one mainboard.
- The parts that differ live on small adapter boards, all joining the mainboard through fixed, defined connectors.

When you switch to a different screen you only swap the small board; the mainboard stays the same. Concretely:

- Display output uses a 30-pin or 40-pin FPC connector with the same LANE / AUX / HPD signals plus power, backlight and dimming pins. Different screens plug in through an adapter board with the same pin definition, and light up with no changes to the mainboard. You can find iPad display adapter boards in my repositories.
- USB expansion: a USB hub chip gives two USB 2.0 outputs on 4-pin connectors, all with the same pin layout. Plug a touch-controller board into one and you get touch; plug a USB expansion board into the other and you get a mouse and keyboard. Both 4-pin ports are optional — leaving them unplugged does not affect the display.
- Audio uses two 2-pin speaker connectors, one for each amplified channel. Audio is optional; you can leave the audio parts and speakers off.
- Button expansion uses one 2-pin connector for an iPad Home button. This is also optional — the mainboard already has its own button, SW1, that does the same job.

The mainboard does not know what screen or device will be attached later. It just does its job: sends the agreed signals and timing to the display connector, leaves link negotiation to the DP source and the screen, sends USB out of the 4-pin ports, sends amplified audio to the speaker ports, and sends the button network to the 2-pin port. Keeping the common parts on the mainboard and handing the differences to small boards is why one mainboard can work with many screens and accessories.

![Modular assembly](photos/dptoipad-pro-ver260723-picture4-en.png)

## Chapter 2: What the Mainboard Does and How to Use It

Everything below is based on the DPTOIPAD-PRO-260723 mainboard. The board silkscreen reads "@MakeCycle DPTOIPAD-PRO-260723", and the software is based on ver260813.

![Board overview](photos/dptoipad-pro-ver260723-picture5.jpg)

### 2.1 Overview and Main Parts

The board can be seen as four areas: power, display and backlight control, USB, and audio. The main parts are:

![Main components](photos/dptoipad-pro-ver260723-picture6.jpg)

| Ref | Part | What it does | Package / note |
|---|---|---|---|
| U8 | CH32X035G8U6 | Main microcontroller, RISC-V, with full-speed USB and a PD PHY | QFN-28; overall control, HID dimming, timing |
| U4 | CH334P | USB 2.0 four-port hub | QFN-16; 1 upstream port, 4 downstream ports |
| U3 | TLV62569DBVR | Buck converter, 5V to 3.3V | SOT-23-5; L = 2.2uH |
| U7 | CH217K | Load switch / power distribution | SOT-23-6; outputs VCCU, controlled by the MCU |
| U5 | DP108T | USB audio decoder (driver-free USB Audio) | TSSOP-24; built-in dual DAC, headphone amp, LDO |
| U6 | LTK5209 | Stereo Class F audio amplifier | ESSOP-10; 2 x 7.9W, anti-clipping |
| DP1 | CAR06-201EN5F | Standard DP input connector | 20-pin |
| USB1 / USB2 | USB-TYPE-C-018 | USB-C sockets | Data port / power port |
| FPC1 | F0502-B-30-15T-R | eDP output connector | 30-pin |
| FPC2 | X05A15L40T | eDP output connector | 40-pin |
| CN3 / CN5 | DMX-4PWB-43 | Internal 4-pin USB outputs | For touch controller and USB expansion board |
| CN4 | XD-1.25-2PWT | 2-pin button header | 1 = KEYB, 2 = GND; 3/4 = mounting pins tied to GND |
| CN7 | HC-CB1.25-8AWT | 8-pin socket | Solder only in battery mode, 6-pin cable to battery board (not released yet) |
| X1 | 12MHz crystal | Clock for the hub | With 18pF load capacitors |

### 2.2 Button, Power On and Power Off

The whole board has one button signal, KEYB. It is connected to both the on-board button SW1 and the 2-pin button header CN4 — electrically they are the same thing. Pressing either one pulls KEYB low and triggers the same logic; it does not matter which you use. CN4 is a 1.25mm socket: pin 1 is KEYB and pin 2 is GND. Solder two wires to these pins and run them to your panel button.

The firmware has two states: **sleep** (`power_state=OFF`) and **running** (`power_state=ON`). The six real-life situations below follow the order you would actually use them.

#### 2.2.1 Situation 1: You Just Connected Power

At power-on the MCU first turns off everything it controls: LCD logic power (LVC) off, backlight (BLEN) off, HPD output (HPDO) low, USB power (VUEN) off, amplifier (PA_SD) off. It reads the saved brightness from flash and enters **sleep**, with `power_state` starting at OFF.

At this point the screen is dark, the USB ports have no power and the computer sees no devices. The LED blinks in the sleep pattern. The main loop runs `task_sleep()` and scans the button every 10ms, waiting for a short press to turn the board on.

One special case: if the button is already held down at power-on for about 1 second (the power-on button check timer is 100 x 10ms), the MCU flips the "blink while sleeping" flag for LD1 and saves it to flash. This is an assembly preference, described in 2.10, and has nothing to do with power on/off.

#### 2.2.2 Situation 2: Short Press in Sleep — Turn On

A short press (held for less than about 500ms; `KEY_LONG_TIME=50` scan cycles) sets `click_flag`. `task_sleep()` then calls `power_control(ON)` and powers up in this exact order:

1. Turn on LCD logic power (LVC pulled low).
2. Wait for the screen's HPD, with a timeout of `HPD_DETECT_TIMEOUT=200ms`. If HPD never arrives, the board turns LCD power off and enters a fast blink loop (LED on 200ms / off 200ms) — this means "no screen detected", and the board does not continue booting.
3. Once HPD is detected, pull HPDO high toward the computer, acting like a connected receiver and triggering the graphics card to start link training.
4. Start PWM at the brightness saved in flash and start the ~3 second backlight delay timer.
5. Turn on USB power, wait 10ms, turn on the amplifier, then start the USB HID device.
6. Set `power_state=ON`, make the LED stay on, clear the heartbeat state (`host_active_flag=0`, `heartbeat_timeout=0`), and start the 1-second heartbeat check.

About 3 seconds later the backlight delay ends, PWM output and BLEN actually turn on, and the screen lights up. What you see is: **press the button → about 3 seconds later the screen lights and the LED stays on, and the computer lists the HID dimming device, the USB sound card and the touch device.**

#### 2.2.3 Situation 3: Short Press While Running — Turn Off (Back to Sleep)

When the board is running and the screen is showing an image, a short press makes `task_run()` call `power_control(OFF)`: it first saves any changed brightness to flash, then pulls HPDO low to tell the computer, waits 200ms, and turns off the amplifier, USB power, PWM output, backlight and LCD power in that order. Finally it takes the USB devices offline, clears the enumeration flags and sets `power_state` back to OFF. The LED goes back to blinking.

What you see is: **the screen goes dark, the LED blinks, and the devices disappear from the computer.** This is a full system sleep — USB is powered down too, which is different from Situation 5 ("screen off only").

One priority rule: if the board is in the "screen off while waiting for the host" state from Situation 5, the button is treated as a **wake-up** and used up (see 2.2.6), so it will not turn the board off.

#### 2.2.4 Situation 4: How the HID Heartbeat Works

Once USB is enumerated, the running loop reads 64-byte HID reports sent by the PC tool (MakeCycleTrayApp); the commands are listed in 2.5.3:

- **0x01 heartbeat**: clears `heartbeat_timeout`, sets `host_active_flag=1` and `wake_up_by_key_flag=0`, then replies 0xAA. The PC tool sends this every 200ms by default.
- **0x02 set brightness / 0x03 read brightness**: changes or reads the PWM duty cycle, see 2.5.3 and 2.5.4.

The key idea: `host_active_flag` means "**a heartbeat has been received at least once**". Only when it is 1 does the firmware use the heartbeat-timeout screen-off rule. If you never run the PC tool and only use the button to change brightness, this flag stays 0 and the screen will **not** turn off for missing heartbeats — so the board works fine without the PC tool.

#### 2.2.5 Situation 5: The Computer Sleeps, Heartbeat Stops — Screen Turns Off Automatically

When the computer goes to sleep, the USB bus stops and the PC tool's heartbeat stops arriving. The firmware uses the missing heartbeat as the sign that the host is asleep and turns the display off.

Every second in the running state it checks: if `host_active_flag=1`, add 1 to `heartbeat_timeout`. Once this passes `HEARTBEAT_TIMEOUT_SEC=1` (about 2 seconds with no heartbeat), and the backlight is on (`bl_status_by_heartbeat=1`), the firmware turns off PWM and the backlight, pulls HPDO low, turns off LCD power, and sets the backlight state to 0.

Note this is **screen-off standby, not power off**: `power_state` stays ON, USB stays enumerated, the amplifier stays powered and the LED stays on. So what you see is "the computer sleeps, the screen goes dark about 2 seconds later, but the board's indicator LED is still on". A button press wakes the screen at any time.

(If the screen was woken by a button and the PC tool never came back, `wake_up_by_key_flag=1`, so the timeout branch stops using the PC tool and keeps the backlight on permanently — see 2.2.6.)

#### 2.2.6 Situation 6: Heartbeat Returns or a Button Press — Display Comes Back

After the screen has gone off from standby, there are two ways back:

**Path A: the computer wakes, heartbeat returns.** USB becomes active again, the PC tool sends heartbeats, and command 0x01 clears the counter and sets `host_active_flag=1`. The running loop sees "heartbeat not timed out but backlight still off" and repeats the full power-up: LCD power on → wait for HPD → HPDO high → restore PWM duty → backlight on. The screen lights by itself; you do not have to touch anything.

**Path B: the computer is still asleep and you press the button.** Any press (short or long) while the backlight is off is read as a **wake-up**, not a power on/off: the firmware turns PWM and the backlight back on, clears the timeout counter, sets `wake_up_by_key_flag=1`, and **uses up this press** (no power off, no dimming). If the PC tool's heartbeat still has not returned about 2 seconds later, the timeout branch sees `wake_up_by_key_flag=1`, stops using the PC tool and keeps the backlight on, putting the board into normal mode that no longer depends on heartbeats.

The difference: Path A redoes LCD power-up and the HPD handshake; Path B only restores PWM and the backlight enable.

### 2.3 Power Supply and the 5V Switching

Power comes into the board through two USB-C sockets: VBUS on USB1 and VBUS2 on USB2. Jumper groups A, B and C on the back pick the source and combine it into VCC5 (about 5V), which then feeds each part of the board. The backlight and the speakers draw a lot of current, and a normal computer USB port usually cannot supply more than 2.5A, so the jumpers let you choose a stronger source.

![Power jumpers](photos/dptoipad-pro-ver260723-picture7.jpg)

#### Jumper Options at a Glance

| Option | USB-C used / cables | Power source | Jumper A | Jumper B | Jumper C | CN7 | Note |
|---|---|---|---|---|---|---|---|
| 1 | 2 / 2 | External power adapter (via USB2 VBUS2) | Open | Shorted | Shorted | Not soldered | Common setup |
| 2 | 1 / 1 | Strong external USB hub (via USB1 VBUS) | Shorted | Shorted | Open | Not soldered | Do not plug straight into a PC USB port |
| 3 | 1 / 1 | External power adapter (no computer) | Shorted or open | Shorted | Open or shorted | Not soldered | No USB: touch, speakers, HID dimming and sleep sync all stop working |
| 4 | 2 / 2 | Battery board (charging via USB2) | Open | Open | Shorted | Soldered | Options 4 and 5 need a battery board that is not ready yet — not recommended |
| 5 | 1 / 1 | Battery board (charging via USB1) | Shorted | Open | Open | Soldered | Do not plug straight into a PC USB port |

#### Option 1: Two USB-C + External Power Adapter (Common)

- USB1 is the data port to the computer; do not use its VBUS, leave jumper A open.
- USB2 is the power port for an external adapter. Short B and C so VBUS2 goes straight to VCC5 as the main supply for the board.

#### Option 2: One USB-C + No Power Adapter

- Use only USB1, for both data and power: short A and B, so USB1 VBUS supplies VCC5 and data and power share one cable.
- This only works when USB1 is connected to a strong, externally powered USB hub. **Do not connect it directly to a computer USB port** — it may overload and damage the computer.

#### Option 3: One USB-C + No Computer + External Power Adapter

- Jumpers: short A and B, or short C and B — either group works (USB1 VBUS or USB2 VBUS2).
- With no computer and no USB data: touch, speakers, HID dimming and the sleep-sync screen-off all stop working.

#### Option 4: Two USB-C + Battery Power (Battery Board Not Ready — Not Recommended)

- USB1 is the data port to the computer; do not use its VBUS, leave jumper A open.
- USB2 is the power port. Short C and open B, and solder CN7: VBUS2 charges the battery board through CN7 pins P5/P6, and the battery board feeds VCC5 back through CN7 pins P3/P4.

#### Option 5: One USB-C + Battery Power (Battery Board Not Ready — Not Recommended)

- Use only USB1 for both data and power: short A, open B, and solder CN7. VBUS charges the battery board through CN7 P5/P6, and the battery board feeds VCC5 back through CN7 P3/P4.
- Same as Option 2: only use a strong, externally powered USB hub. **Do not connect directly to a computer USB port** — it may damage the computer.

#### What Happens After VCC5

1. **VCC3.3 (buck converter)**: VCC5 goes to U3 (TLV62569) and is stepped down to VCC3.3, which powers the MCU, the LCD power switch MOSFET and the status LED. The MCU has no separate supply, so VCC3.3 is always on and cannot be switched off.
2. **VCCU (switchable power)**: VCC5 also goes to load switch U7 (CH217K), which outputs VCCU. The current limit is set by R13 = 22kohm on the ISET pin (matching the datasheet formula ISET = 60k/RSET, minimum 22kohm). U7's enable pin EN# is driven by the MCU's VUEN (PB9, active low), and FLAG# is used for status. VCCU mainly feeds the USB hub's V5 pin, the audio decoder and the external USB ports; the MCU switches it on and off so everything is fully unpowered when not in use.
3. **LVC3.3 (LCD logic power)**: a P-channel MOSFET Q1 (AO3401A) controls the screen's LVC3.3 output on the 30-pin / 40-pin FPC, driven by the MCU's LVC pin (PB6, active low). The screen's logic supply draws quite a lot of current — usually over 300mA at 3.3V — so a MOSFET is used to switch it off.
4. **Backlight power and dimming**: the screen's backlight enable is BLEN (PB3), and brightness is set by PWM. The 30-pin / 40-pin FPC also carries an always-on 5V for the small board's backlight driver (see 2.5).
5. **Amplifier enable and power**: PA_SD (PB12) controls the LTK5209's EN pin for mute on power on/off. Note the amplifier's power comes from a separate VCC5 line straight through — the MCU cannot cut that power and can only mute the chip through the EN pin.

### 2.4 Display Path: DP Input and the FPC Outputs

The display signal goes straight through. The mainboard does not change the video data and does not take part in DP/eDP link negotiation. Its job is to pass the video on unchanged, while the MCU handles HPD and power timing:

- Input: the computer's DP signal comes into DP1 (CAR06-201EN5F).
- Output: these LANE± and AUX± nets run directly to the two eDP output connectors, FPC1 (30-pin) and FPC2 (40-pin). The two connectors have different pin layouts to work with different adapter boards. They also carry logic power, always-on 5V, BLEN and PWM (see 2.5).
- HPD is handled differently: the screen's HPD input goes to the MCU's PA4 (HPDI), and the MCU sends an HPD out from PA3 (HPDO) to the computer's DP port. The main reason for this is to let the MCU check for a screen fault. If the connection is wrong and there is no HPD, the MCU will not turn on BLEN, which avoids damaging the screen.

Note: the mainboard does not take part in DP/eDP link negotiation — it only provides the hardware pin routing and the HPD / power timing. Whether the screen lights up depends on the negotiation between the computer's source (graphics card / driver) and the eDP screen. Common graphics cards such as the 1060, 1660 and 2070 have been tested and work; some low-power mini PCs have incomplete drivers and may not light the screen. For compatibility, see the compatibility notes in the corresponding screen repository (if they exist).

### 2.5 Backlight: Signals, Power and Two Ways to Dim

For backlight the mainboard does four things: it sends two control signals (PWM and BLEN) to the screen or small board, provides one always-on 5V on the 30-pin / 40-pin FPC for the small board's backlight driver, and supports two ways to dim — through HID and through the button.

#### 2.5.1 Backlight Control Signals: PWM and BLEN

The mainboard's main backlight job is to provide two signals: PWM sets the brightness, and BLEN decides whether the backlight is allowed to come on. (Some backlight driver chips have no BL_EN pin — it can be left floating, and then only PWM decides whether the screen lights.)

- PWM dimming: the firmware uses TIM2 channel 4, output on PC0 (with partial remap), 8-bit resolution (period 255), target frequency about 94.1kHz. This frequency avoids two problem areas: below about 200Hz you see visible flicker, and 1kHz–20kHz can make a whining noise. 94.1kHz sits in the recommended 20kHz–200kHz range. Usable brightness is 10 to 255; below 10 there is no PWM output, which means no backlight.
- BLEN enable: BLEN (PB3) is the backlight enable. The firmware pulls it high only after the power-up sequence has finished and the screen's HPD reads high, so a screen that is not ready or is plugged in backwards will not be enabled and damaged.

#### 2.5.2 The Always-On 5V for the Small Board's Backlight Driver

On both eDP output connectors, FPC1 (30-pin) and FPC2 (40-pin), the mainboard reserves an **always-on 5V** — it is present as soon as the board has input power. It is meant for the backlight driver chip on the small board: iPad screens do not include a backlight driver, so the small board has to boost this 5V into LEDA/LEDK to drive the screen's backlight LEDs.

#### 2.5.3 Dimming Method 1: HID Dimming

This is the "computer controls brightness" path. The MCU hangs off downstream port 2 of the hub and enumerates as an HID device (VID=0x1A86, PID=0xFE07, name MakeCycle). The PC tool (MakeCycleTrayApp) sends fixed 64-byte HID reports to set or read the brightness, and the MCU changes the PWM duty as soon as it receives a "set brightness" command. The CH32X035 has a built-in full-speed USB controller with 8 bidirectional endpoints, DMA, a software-controlled 1.5kohm pull-up (Soft Connect) and a USB PD PHY — plenty of capability with very few extra parts.

The HID protocol between the PC tool and the firmware uses fixed 64-byte reports:

| Command | Direction | Payload | Meaning |
|---|---|---|---|
| 0x01 heartbeat | PC to device | none | Sent regularly by the PC tool (every 200ms by default) to show the computer is online; if it stops, the computer is treated as asleep |
| 0x01 heartbeat reply | device to PC | 0xAA | OK |
| 0x02 set brightness | PC to device | brightness 10–255 | Changes the PWM duty immediately |
| 0x02 set reply | device to PC | 0xAA + actual brightness | Confirms the result |
| 0x03 read brightness | PC to device | none | Reads the current brightness |
| 0x03 read reply | device to PC | 0x83 + brightness value | Returns the brightness |

0x02 and 0x03 are for dimming and reading brightness; 0x01 is for checking that the host is online and for the sleep-sync screen-off (see 2.2).

#### 2.5.4 Dimming Method 2: Button Dimming

This is the "change brightness without a computer" path. The on-board SW1 and the button wired to the 2-pin header are in parallel and run the same logic — both buttons dim in exactly the same way. How it works: **hold the button to change brightness continuously**, in the same way as HID command 0x02, both ending at the same PWM duty, so the two methods can be used together. At the lower limit (10) or upper limit (255) the LED blinks to show you have reached the end. A small debounce state machine (SAVE_STATE_*) confirms that the button was released and the brightness has been stable for about 3 seconds before the value is written to flash, so it survives a power cycle.

### 2.6 USB Hub Chip

U4 is a CH334P, a four-port USB 2.0 hub. The idea is that "one USB cable from the computer runs touch, dimming, audio and external expansion at the same time": the upstream port supports high/full speed, the four downstream ports are USB 2.0, it supports both STT and MTT transaction modes, and it has built-in PHY and 1.5kohm pull-ups with very few extra parts. The CH334P is powered from VCCU.

Port assignment:

| Hub port | Net | Goes to | Function |
|---|---|---|---|
| Upstream DPU/DMU | UDP1/UDN1 | USB1 (USB-C data port) | To the computer, upstream for the whole USB subsystem |
| Downstream 1: DP1/DM1 | HDP1/HDN1 | Audio decoder U5, USB_D+/USB_D- | USB audio |
| Downstream 2: DP2/DM2 | HDP2/HDN2 | MCU PC10/PC17, PC11/PC16 | HID dimming |
| Downstream 3: DP3/DM3 | HDP3/HDN3 | CN5 (4-pin) | USB expansion |
| Downstream 4: DP4/DM4 | HDP4/HDN4 | CN3 (4-pin) | USB touch |

So the hub splits the computer's one USB port into audio decoding + HID dimming + two 4-pin ports, with each function on its own downstream port and no interference between them.

### 2.7 The Two 4-Pin USB Ports

CN3 and CN5 have the same pinout: pin 4 is VCCU (5V), pin 3 is USB D-, pin 2 is USB D+, and pin 1 is ground/shield. These are the board's "internal USB 4-pin outputs": the hub expands the computer's USB and sends it out here. Because of the case layout, CN3 is meant for the touch controller board and CN5 for the USB-A expansion board. Electrically they are identical and could be swapped; this split just makes assembly easier.

### 2.8 Audio: USB Decoder, Amplifier and Speaker Connectors

The audio path is "USB decoder → amplifier → speaker connector → speaker". If you do not need speakers, you can leave this part out; it does not affect display or touch.

1. Decoding: U5 (DP108T) is a highly integrated USB 2.0 audio I/O controller that follows USB Audio Class 3.0, with dual DAC, headphone amp, microphone ADC, PLL and a 5V-to-3.3V LDO — driver-free. The DP108T is on hub downstream port 1, so the computer sees a USB sound card. Its left and right line outputs are LOL and LOR.
2. Coupling and amplification: the PAL/PAR outputs from the decoder go through resistors and capacitors into amplifier U6 (LTK5209) at INL/INR. The LTK5209 is a 2 x 7.9W Class F amplifier with anti-clipping, accepts 2.8–7V input, has DRC, and MODE tied to VCC5 puts it in Class D mode; EN is controlled by the MCU's PA_SD (PB12).
3. Output: OUTL_P/N and OUTR_P/N go to CN1 and CN2 (2-pin connectors) for the left and right speakers. The amplifier's power comes straight from a separate VCC5 line.

### 2.9 External USB-A Port (USB Expansion Board)

CN5 (hub downstream 3) is meant for a USB expansion board (the board itself is separate from the mainboard — see its own files) that provides a standard USB-A socket for a flash drive, keyboard, mouse and other low-power USB devices. You can use this standard USB port for other things too. Because the screen and the amplifier use a lot of power, it is not a good idea to plug another power-hungry device into CN5.

### 2.10 Tips for Use and Troubleshooting

1. Power first, signal second: check that VCC5 and VCC3.3 are normal before connecting the screen. A screen adapter board plugged in backwards can damage the screen or the mainboard.
2. Read the LED: fast blinking usually means the screen's HPD was not detected — check the adapter board, the FPC connection and the screen's power.
3. The backlight delay is normal: after power-on and a valid HPD, the firmware waits about 3 seconds before turning on the backlight so the screen can settle.
4. Sync with the host screen: you need to run the PC tool and send heartbeats. When the computer sleeps, USB activity stops, the heartbeat naturally stops, and the firmware turns the screen off about 2 seconds later — this is by design, not a fault. If the PC tool is not running at power-on and you only use the button, this screen-off logic is not triggered.
5. Brightness is saved: it is written to flash about 3 seconds after a change; if you keep changing it quickly, the save happens after the button is released and the value has settled.
6. Status LED behaviour: holding the button at power-on toggles LD1's blink flag (steady on or blinking) and saves it to flash, so you can pick the running indicator style you prefer.

### 2.11 Firmware Download and Flashing

The CH32X035 microcontroller on this mainboard must be flashed with firmware before it can work. The firmware file is in `code-firmware/`; the programming tool (WCHISPStudio), how to enter download mode (hold the BOOT button first, then connect USB power), and the full flashing steps are in [Third-Party Tools and Firmware Flashing](third-party-tools/readme.md).
