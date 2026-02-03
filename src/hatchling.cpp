#include <Arduino.h>
#include <ESP32Servo.h>
#include <TurtleReceiver.h>

// == pin definitions for ESP32 ===
#define SERVO_PIN       27  // claw servo pin (HS channel 0)
#define MR_PIN_FWD      17  // right motor forward
#define ML_PIN_FWD      25  // left motor forward
#define MR_PIN_REV      16  // right motor reverse
#define ML_PIN_REV      26  // left motor reverse

// Pulley pins: PL is original, PR is new opposite pulley
#define PL_UP           19  // Pulley PL up direction
#define PL_DOWN         18  // Pulley PL down direction
#define PR_UP           23  // Pulley PR up direction
#define PR_DOWN         22  // Pulley PR down direction
#define PL_EN_PIN       21  // PL speed (PWM)
#define PR_EN_PIN       14  // PR speed (PWM)

// PWM channels: PL and PR share same speed channel
#define PL_PWM_CH   8   // LEDC channel (8–15) for left pulley
#define PR_PWM_CH   8   // LEDC channel (8–15) for right pulley FIXME: maybe change to 8?
#define PWM_FREQ        1000
#define PWM_RESOLUTION  8   // 8-bit (0–255)

// Claw positions
#define CLAW_OPEN_POS   100 // claw open position (degrees) decreasing angle opens claw
#define CLAW_CLOSED_POS 125 // claw closed position (degrees) increasing angle closes claw

// State vars
bool clawClosed       = false; // track if claw is closed
bool lastClawButton   = false; // track if Z button was pressed
bool driveReversed    = false; // track if drive is reversed
bool lastAButton      = false; // track if A button was pressed

// Objects
Servo clawServo;
NetController controller;

// Function prototypes
void setupPins();
void setupPWM();
void handleClaw();
void handleDrive();
void handlePulley();

void setup() {
    Serial.begin(115200);
    printMacAddress();

    setupPWM();
    setupPins();

    // Claw servo (will attach to HS channel 0)
    clawServo.attach(SERVO_PIN);
    clawServo.write(CLAW_OPEN_POS);
    
    // ESP-NOW controller
    controller.controllerSetup();
}

void loop() {
    handleClaw();
    handleDrive();
    handlePulley();
}

// Setup motor and pulley pins
void setupPins() {
    // Motor direction pins & initial off state
    pinMode(MR_PIN_FWD, OUTPUT); pinMode(MR_PIN_REV, OUTPUT);
    pinMode(ML_PIN_FWD, OUTPUT); pinMode(ML_PIN_REV, OUTPUT);
    digitalWrite(MR_PIN_FWD, LOW); digitalWrite(MR_PIN_REV, LOW);
    digitalWrite(ML_PIN_FWD, LOW); digitalWrite(ML_PIN_REV, LOW);

    // Pulley direction pins & initial off state
    pinMode(PL_UP, OUTPUT); pinMode(PL_DOWN, OUTPUT);
    pinMode(PR_UP, OUTPUT); pinMode(PR_DOWN, OUTPUT);
    digitalWrite(PL_UP, LOW); digitalWrite(PL_DOWN, LOW);
    digitalWrite(PR_UP, LOW); digitalWrite(PR_DOWN, LOW);
}

// Initialize LEDC for pulley speed control
void setupPWM() {
    ledcSetup(PR_PWM_CH, PWM_FREQ, PWM_RESOLUTION); ledcSetup(PL_PWM_CH, PWM_FREQ, PWM_RESOLUTION);
    // Attach both pulley enable pins to same PWM channel
    ledcAttachPin(PR_EN_PIN, PR_PWM_CH); ledcAttachPin(PL_EN_PIN, PL_PWM_CH);
    ledcWrite(PR_PWM_CH, 0); ledcWrite(PL_PWM_CH, 0);
}

// Toggle claw on Joy1Z rising edge
void handleClaw() {
    bool Z_button = controller.getJoy1Z();
    if (Z_button && !lastClawButton) {
        clawClosed = !clawClosed;
        clawServo.write(clawClosed ? CLAW_CLOSED_POS : CLAW_OPEN_POS);
    }
    lastClawButton = Z_button;
}

// Tank drive with reverse toggle on A button
void handleDrive() {
    bool L_button = controller.getL(); // left turn/drive control
    bool R_button = controller.getR(); // right turn/drive control
    bool A_button = controller.getA(); // reverse control

    // Toggle drive direction on A button press
    if (A_button && !lastAButton) {
        driveReversed = !driveReversed;
    }
    lastAButton = A_button;
    bool rev = driveReversed;
    bool turn = false;

    if (L_button && R_button) {
        // forward/backward
        digitalWrite(MR_PIN_FWD, rev ? LOW  : HIGH);
        digitalWrite(MR_PIN_REV, rev ? HIGH : LOW);
        digitalWrite(ML_PIN_FWD, rev ? LOW  : HIGH);
        digitalWrite(ML_PIN_REV, rev ? HIGH : LOW);
    } else if (L_button) {
        // left turn
        digitalWrite(MR_PIN_FWD, turn ? LOW  : HIGH);
        digitalWrite(MR_PIN_REV, turn ? HIGH : LOW);
        digitalWrite(ML_PIN_FWD, turn ? HIGH : LOW);
        digitalWrite(ML_PIN_REV, turn ? LOW  : HIGH);
    } else if (R_button) {
        // right turn
        digitalWrite(MR_PIN_FWD, turn ? HIGH : LOW);
        digitalWrite(MR_PIN_REV, turn ? LOW  : HIGH);
        digitalWrite(ML_PIN_FWD, turn ? LOW  : HIGH);
        digitalWrite(ML_PIN_REV, turn ? HIGH : LOW);
    } else {
        // stop both motors
        digitalWrite(MR_PIN_FWD, LOW); digitalWrite(MR_PIN_REV, LOW);
        digitalWrite(ML_PIN_FWD, LOW); digitalWrite(ML_PIN_REV, LOW);
    }
}

// Pulley control on joystick Y axis
void handlePulley() {
    float y = controller.getJoy1Y(); // –1 (up) to +1 (down)
    if (fabs(y) > 0.025f) {
        bool up = (y < 0);
        // PL moves up/down
        digitalWrite(PL_UP,   up ? HIGH : LOW);
        digitalWrite(PL_DOWN, up ? LOW  : HIGH);
        // PR moves opposite
        digitalWrite(PR_UP,   up ? HIGH  : LOW);
        digitalWrite(PR_DOWN, up ? LOW : HIGH);
        // speed control
        int speed = int(fabs(y) * 255);
        ledcWrite(PR_PWM_CH, speed); ledcWrite(PL_PWM_CH, speed);
    } else {
        // stop pulleys and PWM
        ledcWrite(PR_PWM_CH, 0); ledcWrite(PL_PWM_CH, 0);
        digitalWrite(PL_UP, LOW); digitalWrite(PL_DOWN, LOW);
        digitalWrite(PR_UP, LOW); digitalWrite(PR_DOWN, LOW);
    }
}