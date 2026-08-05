// TB6600 + Arduino UNO + 42BYGH40
// Automatic syringe pump with an external ON/OFF switch
//
// Operation:
// - The program starts automatically when power is applied.
// - Switch ON: Enable the TB6600 and run the pump.
// - Switch OFF: Stop step pulses and disable the TB6600.
// - Switch ON again: Resume from the stopped position.
// - After the target volume is reached, the pump remains stopped.
//
// TB6600 common-anode wiring:
// Arduino 5V -> PUL+
// Arduino 5V -> DIR+
// Arduino 5V -> ENA+
// Arduino D2 -> PUL-
// Arduino D3 -> DIR-
// Arduino D4 -> ENA-
//
// Switch wiring:
// Arduino D7 -> one switch terminal
// Arduino GND -> the other switch terminal
//
// INPUT_PULLUP logic:
// Switch closed = LOW  = Pump ON
// Switch open   = HIGH = Pump OFF

const int STEP_PIN   = 2;
const int DIR_PIN    = 3;
const int ENA_PIN    = 4;
const int SWITCH_PIN = 7;

// Hardware parameters
const float STEPS_PER_REV = 6400.0;  // 200 steps x 32 microsteps
const float MM_PER_REV    = 2.0;     // Linear travel per revolution

// Automatic dispense parameters
const float SYRINGE_ID_MM     = 12.5;    // mm
const float TARGET_FLOW_ML_HR = 10.0;    // mL/hr
const float TARGET_VOLUME_UL  = 5000.0;  // 5.0 mL
const bool FORWARD            = true;

// TB6600 signal settings
// For most common-anode TB6600 drivers:
// ENA- LOW  = enabled
// ENA- HIGH = disabled
const int DRIVER_ENABLE_LEVEL  = LOW;
const int DRIVER_DISABLE_LEVEL = HIGH;

// Active-low step pulse for common-anode wiring
const int STEP_ACTIVE_LEVEL = LOW;
const int STEP_IDLE_LEVEL   = HIGH;

// STEP pulse width in microseconds
const unsigned int STEP_PULSE_WIDTH_US = 5;

// Global variables
unsigned long totalSteps = 0;
unsigned long completedSteps = 0;
unsigned long stepIntervalUs = 0;


// Driver and switch control
void enableDriver(bool enable) {
  digitalWrite(
    ENA_PIN,
    enable ? DRIVER_ENABLE_LEVEL : DRIVER_DISABLE_LEVEL
  );
}

bool isPumpSwitchOn() {
  // The switch connects D7 to GND when turned ON.
  return digitalRead(SWITCH_PIN) == LOW;
}


// Flow and volume calculations

// Calculates the volume displaced by 1 mm of plunger travel.
// 1 mm^3 is equal to 1 uL.
float getUlPerMm(float innerDiameterMm) {
  if (innerDiameterMm <= 0.0) {
    return 0.0;
  }

  float radiusMm = innerDiameterMm / 2.0;
  float areaMm2 = PI * radiusMm * radiusMm;

  return areaMm2;
}


// Calculates the time interval between STEP pulses.
unsigned long calculateStepIntervalUs(
  float flowMlHr,
  float syringeIdMm
) {
  float ulPerMm = getUlPerMm(syringeIdMm);

  if (ulPerMm <= 0.0 || flowMlHr <= 0.0) {
    return 0;
  }

  float stepsPerUl =
    STEPS_PER_REV / (MM_PER_REV * ulPerMm);

  float ulPerHour = flowMlHr * 1000.0;
  float stepsPerHour = ulPerHour * stepsPerUl;
  float stepsPerSecond = stepsPerHour / 3600.0;

  if (stepsPerSecond <= 0.0) {
    return 0;
  }

  unsigned long intervalUs =
    (unsigned long)(1000000.0 / stepsPerSecond);

  // Prevent an excessively short step interval.
  if (intervalUs < 10) {
    intervalUs = 10;
  }

  return intervalUs;
}


// Calculates the total number of steps for the target volume.
unsigned long calculateTotalSteps(
  float volumeUl,
  float syringeIdMm
) {
  float ulPerMm = getUlPerMm(syringeIdMm);

  if (ulPerMm <= 0.0 || volumeUl <= 0.0) {
    return 0;
  }

  float stepsPerMm = STEPS_PER_REV / MM_PER_REV;
  float stepsPerUl = stepsPerMm / ulPerMm;

  return (unsigned long)(volumeUl * stepsPerUl + 0.5);
}


// Delay function with continuous switch monitoring
bool waitWithSwitchCheck(unsigned long waitUs) {
  // Divide long delays into 1 ms segments so the switch
  // can be checked continuously.
  while (waitUs >= 1000) {
    if (!isPumpSwitchOn()) {
      return false;
    }

    delayMicroseconds(1000);
    waitUs -= 1000;
  }

  if (waitUs > 0) {
    if (!isPumpSwitchOn()) {
      return false;
    }

    delayMicroseconds((unsigned int)waitUs);
  }

  return isPumpSwitchOn();
}


// STEP pulse output
bool outputOneStep() {
  // Do not generate a step pulse while the switch is OFF.
  if (!isPumpSwitchOn()) {
    return false;
  }

  digitalWrite(STEP_PIN, STEP_ACTIVE_LEVEL);
  delayMicroseconds(STEP_PULSE_WIDTH_US);
  digitalWrite(STEP_PIN, STEP_IDLE_LEVEL);

  unsigned long remainingIntervalUs = 0;

  if (stepIntervalUs > STEP_PULSE_WIDTH_US) {
    remainingIntervalUs =
      stepIntervalUs - STEP_PULSE_WIDTH_US;
  }

  return waitWithSwitchCheck(remainingIntervalUs);
}


// Initial setup
void setup() {
  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(ENA_PIN, OUTPUT);

  // Use the Arduino internal pull-up resistor.
  pinMode(SWITCH_PIN, INPUT_PULLUP);

  digitalWrite(STEP_PIN, STEP_IDLE_LEVEL);
  digitalWrite(DIR_PIN, FORWARD ? HIGH : LOW);

  // Keep the motor driver disabled during initialization.
  enableDriver(false);

  totalSteps = calculateTotalSteps(
    TARGET_VOLUME_UL,
    SYRINGE_ID_MM
  );

  stepIntervalUs = calculateStepIntervalUs(
    TARGET_FLOW_ML_HR,
    SYRINGE_ID_MM
  );

  completedSteps = 0;
}


// Main control loop
void loop() {
  // Disable the driver if any calculated value is invalid.
  if (totalSteps == 0 || stepIntervalUs == 0) {
    enableDriver(false);
    digitalWrite(STEP_PIN, STEP_IDLE_LEVEL);
    return;
  }

  // Keep the driver disabled after the target volume is reached.
  if (completedSteps >= totalSteps) {
    enableDriver(false);
    digitalWrite(STEP_PIN, STEP_IDLE_LEVEL);
    return;
  }

  // When the pump switch is OFF:
  // 1. Stop generating STEP pulses.
  // 2. Disable the TB6600 output stage.
  // 3. Release motor holding torque.
  if (!isPumpSwitchOn()) {
    enableDriver(false);
    digitalWrite(STEP_PIN, STEP_IDLE_LEVEL);
    delay(10);
    return;
  }

  // Enable the motor driver only while the switch is ON.
  enableDriver(true);

  // Allow the driver output stage to stabilize.
  delayMicroseconds(100);

  // Generate one step only if the switch remains ON.
  if (outputOneStep()) {
    completedSteps++;
  } else {
    // Immediately disable the driver if the switch is turned OFF.
    enableDriver(false);
    digitalWrite(STEP_PIN, STEP_IDLE_LEVEL);
  }
}