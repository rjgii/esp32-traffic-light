# Matter 3-Channel Traffic Light

This PlatformIO project turns a Waveshare ESP32-H2 development board into a
Thread-connected Matter accessory for three independently dimmable 5 V
spotlights. Each spotlight is driven by PWM through its own low-side MOSFET
switch.

## Features

- **Matter over Thread:** Commission the device into a Matter ecosystem. The
  setup code prints the manual pairing code and QR-code URL to the serial
  monitor until the device is commissioned.
- **Three dimmable lights:** Green, yellow, and red spotlights are exposed as
  independent Matter dimmable-light endpoints.
- **Startup sequence:** Once after boot, red, yellow, and green each fade from
  0% to 100% and back to 0% over 2 seconds. Each next light starts 1.5 seconds
  after the previous one, overlapping the fades by 0.5 seconds. Starting a
  game, party, or fade mode interrupts the startup sequence.
- **One-at-a-time mode:** When enabled, turning on one primary light turns the
  other two off. If multiple are already on when this mode is enabled, green
  takes priority, followed by yellow and red.
- **Red-light game (`letsPlayLight`):** Starts with red for 1 second, flashes
  yellow three times (1 second on, 0.5 seconds off), then turns green on for a
  random 2–5 seconds. The game then runs a 30-second phase that randomly turns
  on a primary light that is currently off. One-at-a-time mode is enabled for
  the game and remains enabled after the game ends until separately disabled
  or another mode turns it off.
- **Party mode (`partyModeLight`):** Starts all three lights on, then each
  light independently alternates on and off for random intervals of 0.5–2
  seconds. Multiple lights can be on at once.
- **Fade mode (`fadeModeLight`):** Fades each light from off to a random peak
  between 0% and 100%, then back to off over an 8-second cycle. The lights
  overlap their fades, starting the next color every 4 seconds in green →
  yellow → red order, then repeat.
- **Exclusive modes:** Enabling one of the game, party, or fade modes stops
  the other two first. These modes also disable one-at-a-time mode when needed.

## Build and commission

1. Open this folder in VS Code with the PlatformIO extension installed.
2. Build and upload the `esp32-h2-devkitm-1` environment, or run:

   ```sh
   pio run -e esp32-h2-devkitm-1
   pio run -e esp32-h2-devkitm-1 -t upload
   ```

3. Open the serial monitor at **115200 baud**. When the device is not yet
   commissioned, the manual pairing code and QR-code URL are printed there.
4. Commission the device using a Matter controller that supports Thread.

The project is configured for the ESP32-H2 DevKitM-1, Arduino framework, and
the `matter.csv` partition layout.

## Hardware

### Bill of materials

- 1 × Waveshare ESP32-H2 development board
- 3 × RFP30N06LE (P30N06LE) logic-level N-channel MOSFETs
- 3 × 5 V mini LED spotlights, approximately 1 W / 200 mA each
- 3 × 220 Ω resistors for the MOSFET gates
- 3 × 10 kΩ resistors for gate-to-source pull-downs
- 1 × USB-C cable and regulated 5 V USB supply rated for at least 1 A
- Optional: 100–470 µF electrolytic capacitor, rated 10 V or higher, across
  the 5 V and ground rails

### Channel mapping

| Light | ESP32-H2 output | MOSFET | Spotlight connection |
| --- | --- | --- | --- |
| Green | GPIO 1 | Q1 | Spotlight 1 negative lead to Q1 drain |
| Yellow | GPIO 2 | Q2 | Spotlight 2 negative lead to Q2 drain |
| Red | GPIO 3 | Q3 | Spotlight 3 negative lead to Q3 drain |

### Wiring

Use the MOSFET as a low-side switch for each spotlight:

1. Connect the ESP32-H2 **5 V** pin to the positive lead of all three
   spotlights.
2. Connect each spotlight's negative lead to the **drain** of its MOSFET.
3. Connect each MOSFET **source** to ground. Join the ESP32-H2 ground and all
   spotlight/MOSFET grounds to a common ground rail.
4. Connect GPIO 1, GPIO 2, and GPIO 3 to the respective MOSFET **gate** through
   a 220 Ω resistor.
5. Connect a 10 kΩ resistor between each MOSFET gate and source to keep the
   spotlight off while the GPIO is floating during startup.

For the RFP30N06LE, when viewing the front printed label with the legs pointing
down, the guide's pinout is: pin 1 (left) gate, pin 2 (center and metal tab)
drain, and pin 3 (right) source. Confirm the pinout against the datasheet for
the exact MOSFET being used before wiring.

#### Full 3-channel system schematic

```text
  [5V USB WALL CHARGER (1A–2A)]
               │
        (USB-C Cable)
               ▼
┌──────────────────────┐
│ WAVESHARE ESP32-H2   │
│                      │      ┌───────────┐   ┌───────────┐   ┌───────────┐
│   5V (VBUS Out) ─────┼──────┤  LED 1    │───┤  LED 2    │───┤  LED 3    │  (+5V Rail)
│                      │      │ (+) Red   │   │ (+) Red   │   │ (+) Red   │
│                      │      │           │   │           │   │           │
│                      │      │ (-) Black │   │ (-) Black │   │ (-) Black │
│                      │      │     │     │   │     │     │   │     │     │
│                      │      │     ▼     │   │     ▼     │   │     ▼     │
│                      │      │    [D]    │   │    [D]    │   │    [D]    │
│   GPIO 1 ────────────┼─[220Ω]──►[G] Q1 │   │    [G] Q2 │   │    [G] Q3 │
│                      │      │    [S]    │   │    [S]    │   │    [S]    │
│   GPIO 2 ───┐        │      │     │     │   │     │     │   │     │     │
│   GPIO 3 ───┼─┐      │      │ (10kΩ G-S)│   │ (10kΩ G-S)│   │ (10kΩ G-S)│
│             │ │      │      │     │     │   │     │     │   │     │     │
│   GND ──────┼─┼──────┼──────┴─────┴─────┴───┴─────┴─────┴───┴─────┴─────┴──► COMMON GROUND RAIL
└─────────────┼─┼──────┘            ▲               ▲               ▲
              │ │                   │               │               │
              │ └───────────────────│───────────────│───────[220Ω]──┘ (To Q3 Gate)
              └─────────────────────│───────[220Ω]──┘                 (To Q2 Gate)
                                    └─── (Each Q1/Q2/Q3 has 10kΩ across Pin 1 & Pin 3)
```

#### Close-up: single MOSFET channel and 10 kΩ resistor placement

```text
                [ RFP30N06LE ]
                 │    │    │
         (Pin 1) │    │    │ (Pin 3)
          Gate   │    │    │  Source
                 │    │    │
  ESP32 ──[220Ω]─┼────┼────┼───► To Common Ground (GND)
  GPIO           │    │    ▲
                 │    │    │
                 └─[ 10kΩ ]┘     <-- Bridges directly across Pin 1 & Pin 3
                      │
                   (Pin 2)
                    Drain ─────► To LED Black (–) Wire
```

### Power and safety

- Power the spotlights from the board's **5 V/VBUS** rail, not from its 3.3 V
  pin or a GPIO. Verify the development board's 5 V rail and USB power-path
  ratings before connecting the lights. The three spotlights draw about
  600 mA combined at their stated current; use a suitable supply with margin.
- Avoid running all three spotlights at full brightness from a low-current PC
  USB port. A regulated 5 V wall supply rated 1–2 A is recommended.
- Keep the MOSFET metal tabs (drains) from touching one another or other
  conductive surfaces.
- Use GPIO 1, 2, and 3 as shown. Avoid GPIO 8, 9, and 25 and other board
  strapping or reserved pins; consult the development board documentation.
- If adding the optional electrolytic capacitor, connect its positive lead to
  5 V and its negative lead to ground.