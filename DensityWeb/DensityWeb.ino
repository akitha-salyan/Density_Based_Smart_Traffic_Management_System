// ==========================================
// 4-Way Smart Traffic - FINAL STABLE VERSION
// ==========================================

const int dataPin  = 2;
const int clockPin = 3;
const int latchPin = 4;
const int trigPins[] = {5, 7, 9, 11};
const int echoPins[] = {6, 8, 10, 12};

const unsigned long yellowDuration = 2000;
const unsigned long normalGreen    = 5000; 
const unsigned long priorityGreen  = 8000; 
const int densityThreshold = 10; 

// --- STABILITY TIMER (Prevents passing cars from triggering alerts) ---
const unsigned long congestionConfirmTime = 2500; 
unsigned long presenceTimers[] = {0, 0, 0, 0}; 

unsigned long previousMillis = 0;
unsigned long currentDuration = 0;
bool laneHighDensity[] = {false, false, false, false};

enum Lane  { LANE1, LANE2, LANE3, LANE4 };
enum State { GREEN, YELLOW };

Lane  currentLane  = LANE1;
State currentState = GREEN;
int pendingManualLane = -1;
bool manualOverrideActive = false;
int returnLane = -1; 

void sendData(byte ic2, byte ic1) {
  digitalWrite(latchPin, LOW);
  shiftOut(dataPin, clockPin, MSBFIRST, ic2); 
  shiftOut(dataPin, clockPin, MSBFIRST, ic1); 
  digitalWrite(latchPin, HIGH);
}

long getDistance(int laneIndex) {
  digitalWrite(trigPins[laneIndex], LOW);
  delayMicroseconds(2);
  digitalWrite(trigPins[laneIndex], HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPins[laneIndex], LOW);
  long duration = pulseIn(echoPins[laneIndex], HIGH, 15000); 
  if (duration == 0) return 999;
  return duration / 58;
}

void updateWebServer() {
  Serial.print("L:"); Serial.print(currentLane + 1);
  Serial.print("|S:"); Serial.print(currentState == GREEN ? "GREEN" : "YELLOW");
  for(int i=0; i<4; i++) {
    Serial.print("|D"); Serial.print(i+1); Serial.print(":");
    Serial.print(laneHighDensity[i]);
  }
  Serial.println();
}

void setup() {
  Serial.begin(9600);
  pinMode(dataPin, OUTPUT); pinMode(clockPin, OUTPUT); pinMode(latchPin, OUTPUT);
  for(int i=0; i<4; i++) { pinMode(trigPins[i], OUTPUT); pinMode(echoPins[i], INPUT); }
  currentDuration = normalGreen;
  previousMillis = millis();
}

void loop() {
  unsigned long now = millis();

  // 1. SMART SENSOR SCAN (Stability Timer)
  bool changeDetected = false;
  for (int i = 0; i < 4; i++) {
    long d = getDistance(i);
    bool oldStatus = laneHighDensity[i];
    if (d > 0 && d < densityThreshold) {
      if (presenceTimers[i] == 0) presenceTimers[i] = now;
      else if (now - presenceTimers[i] >= congestionConfirmTime) laneHighDensity[i] = true;
    } else {
      presenceTimers[i] = 0;
      laneHighDensity[i] = false;
    }
    if(oldStatus != laneHighDensity[i]) changeDetected = true;
  }
  if(changeDetected) updateWebServer();

  // 2. MANUAL OVERRIDE RECEIVER
  if (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd >= '1' && cmd <= '4') {
      pendingManualLane = cmd - '1';
      manualOverrideActive = true;
      if (returnLane == -1) returnLane = (int)currentLane; 
      if (currentState == GREEN) {
           currentState = YELLOW; previousMillis = now; currentDuration = yellowDuration;
           updateWebServer();
      }
    }
  }

  // 3. STATE MACHINE (Bookmark Logic)
  if (now - previousMillis >= currentDuration) {
    previousMillis = now;
    if (currentState == GREEN) {
      currentState = YELLOW; currentDuration = yellowDuration;
    } else {
      currentState = GREEN;
      if (manualOverrideActive) {
        currentLane = (Lane)pendingManualLane;
        currentDuration = priorityGreen;
        manualOverrideActive = false; pendingManualLane = -1;
      } else if (returnLane != -1) {
        currentLane = (Lane)returnLane;
        currentDuration = normalGreen;
        returnLane = -1; 
      } else {
        bool densityFound = false;
        for(int i=1; i<=4; i++) {
            int next = (currentLane + i) % 4;
            if(laneHighDensity[next]) {
                returnLane = (int)currentLane;
                currentLane = (Lane)next;
                currentDuration = priorityGreen;
                densityFound = true; break;
            }
        }
        if(!densityFound) {
            currentLane = (Lane)((currentLane + 1) % 4);
            currentDuration = normalGreen;
        }
      }
    }
    updateWebServer();
  }

  // 4. LED OUTPUTS
  if (currentState == YELLOW) {
    switch(currentLane) {
      case LANE1: sendData(B00001001, B00001010); break;
      case LANE2: sendData(B00001001, B00010001); break;
      case LANE3: sendData(B00001010, B00001001); break;
      case LANE4: sendData(B00010001, B00001001); break;
    }
  } else {
    switch (currentLane) {
      case LANE1: sendData(B00001001, B00001100); break; 
      case LANE2: sendData(B00001001, B00100001); break; 
      case LANE3: sendData(B00001100, B00001001); break; 
      case LANE4: sendData(B00100001, B00001001); break; 
    }
  }
}