// TB6600 + Arduino UNO + 42BYGH40
// Automatic one-shot dispense version
// Wiring (common-anode):
// 5V  -> PUL+, DIR+, ENA+
// D2  -> PUL-
// D3  -> DIR-
// D4  -> ENA-
//
// Motor power supply:
// V+ / V- -> external DC supply
//
// Motor coils:
// A+/A- , B+/B- -> stepper coil pairs

const int STEP_PIN = 2;
const int DIR_PIN  = 3;
const int ENA_PIN  = 4;

// Hardware parameters
const float STEPS_PER_REV = 6400.0;  // 200 steps * 32 microstep
const float MM_PER_REV    = 2.0;      // linear travel per revolution

// Automatic dispense parameters
const float SYRINGE_ID_MM      = 12.5;    // mm
const float TARGET_FLOW_ML_HR  = 10.0;     // mL/hr
const float TARGET_VOLUME_UL   = 5000.0;  // 5.0 mL
const bool  FORWARD            = true
;

// TB6600 enable is typically active-low in this wiring
void enableDriver(bool enable) {
  digitalWrite(ENA_PIN, enable ? HIGH : LOW);
}

// Calculate uL moved per 1 mm travel from syringe inner diameter
float getUlPerMm(float innerDiameterMm) {
  if (innerDiameterMm <= 0.0) return 0.0;
  float radiusMm = innerDiameterMm / 2.0;
  float areaMm2 = PI * radiusMm * radiusMm; // mm^2
  return areaMm2; // 1 mm travel => mm^3 = uL
}

unsigned long calcStepIntervalUs(float flow_ml_hr, float syringeIdMm) {
  float ulPerMm = getUlPerMm(syringeIdMm);
  if (ulPerMm <= 0.0) return 0;

  float stepsPerUl = STEPS_PER_REV / (MM_PER_REV * ulPerMm);
  float ulPerHour = flow_ml_hr * 1000.0;
  float stepsPerHour = ulPerHour * stepsPerUl;
  float stepsPerSec = stepsPerHour / 3600.0;

  if (stepsPerSec <= 0.0) return 0;

  unsigned long intervalUs = (unsigned long)(1000000.0 / stepsPerSec);
  if (intervalUs < 10) intervalUs = 10;  // safe lower bound
  return intervalUs;
}

unsigned long calcTotalSteps(float volume_ul, float syringeIdMm) {
  float ulPerMm = getUlPerMm(syringeIdMm);
  if (ulPerMm <= 0.0) return 0;

  float stepsPerUl = STEPS_PER_REV / (MM_PER_REV * ulPerMm);
  return (unsigned long)(volume_ul * stepsPerUl + 0.5);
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

void pulseStep(unsigned long intervalUs) {
  // active-low pulse for common-anode wiring
  digitalWrite(STEP_PIN, LOW);
  delayMicroseconds(5);
  digitalWrite(STEP_PIN, HIGH);

  if (intervalUs > 5) {
    delayLongMicroseconds(intervalUs - 5);
  } else {
    delayMicroseconds(5);
  }
}

void dispenseVolume(float syringeIdMm, float volume_ul, float flow_ml_hr, bool forward) {
  unsigned long stepIntervalUs = calcStepIntervalUs(flow_ml_hr, syringeIdMm);
  unsigned long totalSteps = calcTotalSteps(volume_ul, syringeIdMm);

  if (stepIntervalUs == 0 || totalSteps == 0) {
    Serial.println("Error: invalid parameters.");
    return;
  }

  digitalWrite(DIR_PIN, forward ? HIGH : LOW);
  delayMicroseconds(10);

  enableDriver(true);
  delay(10);

  Serial.print("Moving steps: ");
  Serial.println(totalSteps);
  Serial.print("Step interval (us): ");
  Serial.println(stepIntervalUs);

  for (unsigned long i = 0; i < totalSteps; i++) {
    pulseStep(stepIntervalUs);
  }

  enableDriver(false);
}

void setup() {
  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(ENA_PIN, OUTPUT);

  digitalWrite(STEP_PIN, HIGH);
  digitalWrite(DIR_PIN, LOW);
  enableDriver(false);

  Serial.begin(115200);

  Serial.println("TB6600 automatic pump starting.");
  Serial.println("-------------------------");

  float ulPerMm = getUlPerMm(SYRINGE_ID_MM);

  Serial.println("Automatic settings:");
  Serial.print("Syringe ID (mm): ");
  Serial.println(SYRINGE_ID_MM, 3);
  Serial.print("Calculated uL per mm: ");
  Serial.println(ulPerMm, 6);
  Serial.print("Target flow (mL/hr): ");
  Serial.println(TARGET_FLOW_ML_HR, 3);
  Serial.print("Target volume (uL): ");
  Serial.println(TARGET_VOLUME_UL, 3);
  Serial.print("Direction: ");
  Serial.println(FORWARD ? "Forward" : "Backward");

  dispenseVolume(
    SYRINGE_ID_MM,
    TARGET_VOLUME_UL,
    TARGET_FLOW_ML_HR,
    FORWARD
  );

  Serial.println("Dispense complete.");
}

void loop() {
  // One automatic dispense cycle per power-up/reset.
}
