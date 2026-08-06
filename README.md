# ESPinning Syringe Pump Controller

Syringe Pump Controller using Arduino UNO & TB6600 Stepper Driver.

Arduino UNO와 TB6600 스테퍼 드라이버를 이용한 자동 정밀 시린지 펌프 컨트롤러.
전원을 인가하거나 Arduino를 리셋하면 
한 번 토출하고 정지합니다.

## 하드웨어

- Arduino UNO
- TB6600 Stepper Motor Driver
- 42BYGH40 Stepper Motor
- 2 mm/rev Lead Screw
- External 24 V DC Power Supply
- 3단자 ON-ON SPDT Toggle Switch

## Sketch

Open the following files from Arduino IDE.

```text
tb6600_pump_serial_input/tb_6600_pump_serial_input.ino
tb6600_pump_serial_input_switch/tb6600_pump_serial_input_switch.ino
```

- `tb_6600_pump_serial_input.ino`: Without toggle switch
- `tb6600_pump_serial_input_switch.ino`: With toggle switch

260806 PVDF spinning parameters:
```cpp
const float SYRINGE_ID_MM      = 4.96;    // mm
const float TARGET_FLOW_ML_HR  = 1.0;     // mL/hr
const bool  FORWARD            = true;
```

Parameter can be changed using the pump parameters.

## Arduino UNO ↔ TB6600 Wiring

This sketch uses a **common anode** signal wiring method.

| TB6600 | Arduino UNO | Function |
|---|---|---|
| `PUL+` | `5V` | Common anode for step input |
| `PUL-` | `D2` | Step pulse |
| `DIR+` | `5V` | Common anode for direction input |
| `DIR-` | `D3` | Rotation direction |
| `ENA+` | `5V` | Common anode for activation input |
| `ENA-` | `D4` | Driver activation |
| Toggle Switch `COM` | `D10` | RUN/PAUSE input |
| Toggle Switch External Terminal | `GND` | Connect to D7 LOW at RUN position |
| `VCC` | External Power `+24V` | Motor drive power |
| `GND` | External Power `0V` | Motor power return |
| `A+`, `A-` | Motor Coil Pair | Motor Phase A |
| `B+`, `B-` | Motor Other Coil Pair | Motor Phase B |

*Note: Motor wiring colors vary by manufacturer. Use a multimeter to measure resistance or continuity to identify the two coil pairs.*

The toggle switch should be connected with its center `COM` terminal to `D10`, and one of the outer terminals corresponding to the desired RUN position to the Arduino `GND`. The other outer terminal remains unused. Since terminal arrangements may vary by product, use a multimeter to check continuity between `COM` and the RUN position with the power off. Since the Arduino's internal pull-up resistors are used, no external resistors are required.

> In common anode wiring, `enableDriver()` is configured as `LOW=enable`, `HIGH=disable`. Since the ENA polarity can vary depending on the TB6600 compatible product, verify the actual driver input polarity first if the motor does not activate.

## TB6600 DIP Settings

Settings are based on the TB6600 compatible driver table shown in the photo. Change the switches while the power is OFF.

| Purpose | SW1 | SW2 | SW3 |
|---|---|---|---|
| 1/32 Microstep, 6400 pulse/rev | OFF | OFF | OFF |

| Set Current | Peak Current | SW4 | SW5 | SW6 |
|---:|---:|---|---|---|
| 1.5 A | 1.7 A PK | ON | ON | OFF |
| 2.0 A | 2.2 A PK | ON | OFF | OFF |

Do not exceed the rated current of the motor from the nameplate or datasheet. If the specific model is unknown, it is safer to start testing at 1.5 A.

## Operational Logic

1. `setup()` initializes the PUL, DIR, and ENA pins as outputs.
2. The cross-sectional area and the number of steps required per 1 µL are calculated based on the syringe's inner diameter.
3. The mL/hr flow rate is converted into steps per second and pulse intervals.
4. The TB6600 outputs pulses for the total number of steps required for the target volume.
5. If the toggle switch is OFF, the TB6600 is disabled and dispensing is paused.
6. If the switch is flipped back to ON, dispensing resumes from the remaining steps.
7. The driver is disabled after dispensing is complete.
8. Since `loop()` is empty, the operation runs only once per power-on or reset.

For long pulse intervals, the `delayLongMicroseconds()` function handles the duration by splitting it into milliseconds and microseconds, ensuring it does not exceed the Arduino UNO's `delayMicroseconds()` limit even at low flow rates such as 1 mL/hr.

## Upload and Verification

1. Select **Arduino UNO** as the board in the Arduino IDE.
2. Select the connected port and upload the sketch.
3. Connect the TB6600 motor power.
4. Switch the toggle switch to the RUN position.
5. Apply power or reset the Arduino to start automatic dispensing.
6. Switching the toggle switch to the opposite position during dispensing will pause it; switching it back to RUN will resume from where it left off.
7. If necessary, check the calculated values and progress information on the Serial Monitor (115200 baud). Serial input is not supported.
