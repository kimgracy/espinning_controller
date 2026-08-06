// TB6600 + Arduino UNO + 42BYGH40
//
// Common-anode wiring:
// 5V  -> PUL+, DIR+, ENA+
// D2  -> PUL-
// D3  -> DIR-
// D4  -> ENA-
//
// Switch:
// Pin 10 -> one side of switch
// GND    -> other side of switch
//
// Operation:
// Switch CLOSED (LOW)  -> motor runs (Driver ENABLED)
// Switch OPEN  (HIGH)  -> motor stops (Driver DISABLED)

const int STEP_PIN   = 2;
const int DIR_PIN    = 3;
const int ENA_PIN    = 4;
const int SWITCH_PIN = 10;

// Hardware parameters
const float STEPS_PER_REV = 6400.0;  // 200 full steps * 32 microsteps
const float MM_PER_REV    = 2.0;     // Linear travel per revolution

// Pump parameters
const float SYRINGE_ID_MM     = 4.69;
const float TARGET_FLOW_ML_HR = 0.1;
const bool FORWARD            = true;

// ENA is active HIGH for this setup
void enableDriver(bool enable) {
  digitalWrite(ENA_PIN, enable ? HIGH : LOW);
}

// Calculate microliters displaced per millimeter of plunger travel
float getUlPerMm(float innerDiameterMm) {
  if (innerDiameterMm <= 0.0) {
    return 0.0;
  }

  float radiusMm = innerDiameterMm / 2.0;
  float areaMm2 = PI * radiusMm * radiusMm;

  // area in mm² * 1 mm travel = mm³
  // 1 mm³ = 1 µL
  return areaMm2;
}

// Calculate the time between step pulses for the requested flow rate
unsigned long calcStepIntervalUs(float flowMlHr, float syringeIdMm) {
  float ulPerMm = getUlPerMm(syringeIdMm);

  if (ulPerMm <= 0.0 || flowMlHr <= 0.0) {
    return 0;
  }

  float stepsPerMm = STEPS_PER_REV / MM_PER_REV;
  float stepsPerUl = stepsPerMm / ulPerMm;

  float ulPerHour = flowMlHr * 1000.0;
  float stepsPerSecond = (ulPerHour * stepsPerUl) / 3600.0;

  if (stepsPerSecond <= 0.0) {
    return 0;
  }

  unsigned long intervalUs =
      (unsigned long)(1000000.0 / stepsPerSecond);

  // Prevent pulses from becoming too fast
  if (intervalUs < 10) {
    intervalUs = 10;
  }

  return intervalUs;
}

void delayLongMicroseconds(unsigned long delayUs) {
  if (delayUs >= 1000) {
    delay(delayUs / 1000);
    delayUs %= 1000;
  }

  if (delayUs > 0) {
    delayMicroseconds((unsigned int)delayUs);
  }
}

void setup() {
  Serial.begin(9600); 
  
  // Wait for Serial to initialize
  while (!Serial) {
    ; 
  }

  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(ENA_PIN, OUTPUT);
  
  // INPUT_PULLUP 사용: 스위치가 GND에 연결되면 LOW, 끊기면 HIGH
  pinMode(SWITCH_PIN, INPUT_PULLUP);

  digitalWrite(STEP_PIN, HIGH);
  digitalWrite(DIR_PIN, FORWARD ? HIGH : LOW);

  enableDriver(false); // 초기 상태는 꺼짐
  
  Serial.println("--- System Initialized ---");
  Serial.println("Step: D2, Dir: D3, ENA: D4, Switch: D10 (Pull-up)");
  Serial.println("Logic: Switch CLOSED (LOW) -> Motor ON");
  Serial.println("---------------------------");
}

void loop() {
  static unsigned long previousStepUs = 0;
  static unsigned long lastDebugTime = 0;

  const unsigned long stepIntervalUs =
      calcStepIntervalUs(TARGET_FLOW_ML_HR, SYRINGE_ID_MM);

  // 스위치 상태 읽기 (INPUT_PULLUP이므로 눌리면 LOW)
  bool isSwitchClosed = (digitalRead(SWITCH_PIN) == LOW);

  if (isSwitchClosed && stepIntervalUs > 0) {
    // 스위치가 눌렸을 때 (LOW): 드라이버 활성화 및 모터 구동
    enableDriver(true);

    unsigned long currentUs = micros();
    if ((unsigned long)(currentUs - previousStepUs) >= stepIntervalUs) {
      previousStepUs = currentUs;

      digitalWrite(STEP_PIN, LOW);
      delayMicroseconds(5);
      digitalWrite(STEP_PIN, HIGH);
    }
  } else {
    // 스위치가 열렸을 때 (HIGH): 드라이버 비활성화 (모터 정지)
    enableDriver(false);
    previousStepUs = micros(); // 타이머 리셋
  }

  // --- 디버깅 출력 (0.5초마다 한 번씩 수행) ---
  if (millis() - lastDebugTime > 500) {
    lastDebugTime = millis();
    
    Serial.print("Switch: ");
    Serial.print(isSwitchClosed ? "CLOSED (ON)" : "OPEN (OFF)");
    Serial.print(" | Driver: ");
    Serial.println(isSwitchClosed ? "ENABLED" : "DISABLED");
  }
}
