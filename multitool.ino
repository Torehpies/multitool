#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Pins
const int startButton = 2;
const int resetButton = 3;
const int buzzerPin = 4;

// App States
enum AppMode { POMODORO, DICE, COLOR_GAME, TIGER_DRAGON, HIGH_LOW, BACCARAT, RED_DOG };
AppMode currentApp = POMODORO;

// Mode Switch Variables
unsigned long buttonPressTime = 0;
bool modeSwitched = false;

// Shared Variables
const char* cardRanks[] = {"?", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

// 1. Pomodoro
enum PomoState { IDLE, WORK, BREAK };
PomoState pomoState = IDLE;
long timeLeft = 1500; 
unsigned long lastTick = 0;
bool isPaused = true;

// 2. Dice & 3. Color
int diceRoll = 0;
const char* colors[] = {"WHT", "PNK", "BLU", "YLW", "RED", "GRN"};
int selectedColors[3] = {-1, -1, -1};

// 4-7. Card Game Variables
int tigerCard = 0, dragonCard = 0;
int curCard = 0, prevCard = 0;
int bacP1 = 0, bacP2 = 0, bacB1 = 0, bacB2 = 0;
int rd1 = 0, rd2 = 0, rd3 = 0; 

void setup() {
  pinMode(startButton, INPUT_PULLUP);
  pinMode(resetButton, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  randomSeed(analogRead(0));
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { for(;;); }
  display.setTextColor(SSD1306_WHITE);
  tone(buzzerPin, 1500, 100);
}

void loop() {
  handleButtons();
  display.clearDisplay();
  switch (currentApp) {
    case POMODORO:     runPomodoro();    break;
    case DICE:         runDice();        break;
    case COLOR_GAME:   runColorGame();   break;
    case TIGER_DRAGON: runTigerDragon(); break;
    case HIGH_LOW:     runHighLow();     break;
    case BACCARAT:     runBaccarat();    break;
    case RED_DOG:      runRedDog();      break;
  }
  display.display();
}

void handleButtons() {
  if (digitalRead(resetButton) == LOW) {
    if (buttonPressTime == 0) buttonPressTime = millis();
    if (millis() - buttonPressTime > 1500 && !modeSwitched) {
      currentApp = (AppMode)((currentApp + 1) % 7);
      tone(buzzerPin, 1000, 200); 
      modeSwitched = true;
      fullReset(); 
    }
  } else {
    if (buttonPressTime > 0 && !modeSwitched) {
        fullReset();
        tone(buzzerPin, 800, 100);
    }
    buttonPressTime = 0;
    modeSwitched = false;
  }

  if (digitalRead(startButton) == LOW) {
    switch (currentApp) {
      case POMODORO:
        isPaused = !isPaused;
        if (pomoState == IDLE) pomoState = WORK;
        tone(buzzerPin, 1500, 50);
        break;
      case DICE:         rollDice();         break;
      case COLOR_GAME:   rollColorDice();    break;
      case TIGER_DRAGON: rollTigerDragon();  break;
      case HIGH_LOW:     revealNextCard();   break; 
      case BACCARAT:     rollBaccarat();     break;
      case RED_DOG:      rollRedDog();       break;
    }
    delay(300); 
  }
}

void fullReset() {
  pomoState = IDLE; timeLeft = 1500; isPaused = true;
  selectedColors[0] = -1; diceRoll = 0;
  tigerCard = 0; dragonCard = 0;
  curCard = 0; prevCard = 0;
  bacP1 = 0; bacP2 = 0; bacB1 = 0; bacB2 = 0;
  rd1 = 0; rd2 = 0; rd3 = 0;
}

// --- GRAPHIC HELPERS ---
void drawCard(int x, int y, int val, const char* label) {
  display.setTextSize(1);
  display.drawRoundRect(x, y, 22, 26, 3, SSD1306_WHITE);
  if (val > 0) {
    if (val == 10) display.setCursor(x+5, y+9); else display.setCursor(x+8, y+9);
    display.print(cardRanks[val]);
  } else {
    display.setCursor(x+8, y+9); display.print("?");
  }
}

// --- RED DOG (FIXED UI) ---
void rollRedDog() {
  rd3 = 0; // Ensure middle card is hidden at start of roll
  for(int i=0; i<10; i++) {
    rd1 = random(1, 14);
    rd2 = random(1, 14);
    // Only set rd3 on the final iteration
    if (i == 9) rd3 = random(1, 14); 
    
    display.clearDisplay(); 
    runRedDog(); 
    display.display();
    tone(buzzerPin, 900 + (i*80), 20); 
    delay(70);
  }
}

void runRedDog() {
  display.setTextSize(1);
  display.setCursor(0, 0); display.print("RED DOG");
  
  if (rd1 == 0) {
    display.setCursor(50, 15); display.print("BET?");
  } else {
    int low = min(rd1, rd2);
    int high = max(rd1, rd2);
    int spread = (high - low > 0) ? (high - low - 1) : 0;
    
    display.setCursor(85, 0); display.print("SPR:"); display.print(spread);
    
    // Draw the three cards
    drawCard(5, 6, rd1, "");
    drawCard(101, 6, rd2, "");
    drawCard(53, 6, rd3, ""); // drawCard handles the "?" if rd3 is 0
    
    if (rd3 > 0) {
      display.setCursor(53, 24);
      if (rd3 > low && rd3 < high) display.print("WIN!");
      else if (rd3 == rd1 && rd3 == rd2) display.print("TRIPS!"); // 3-of-a-kind bonus
      else display.print("LOSE");
    }
    // Removed the manual "?" print here to fix the double-question issue
  }
}

// --- BACCARAT ---
int getBacScore(int c1, int c2) {
  auto val = [](int c) { return (c >= 10) ? 0 : c; };
  return (val(c1) + val(c2)) % 10;
}

void rollBaccarat() {
  for(int i=0; i<8; i++) {
    bacP1 = random(1, 14); bacP2 = random(1, 14);
    bacB1 = random(1, 14); bacB2 = random(1, 14);
    display.clearDisplay(); runBaccarat(); display.display();
    tone(buzzerPin, 1000 + (i*100), 20); delay(60);
  }
}

void runBaccarat() {
  display.setTextSize(1);
  display.setCursor(0, 0); display.print("PLAYER");
  display.setCursor(90, 0); display.print("BNKR");
  if (bacP1 == 0) {
    display.setCursor(35, 15); display.print("DEAL?");
  } else {
    drawCard(5, 6, bacP1, ""); drawCard(28, 6, bacP2, "");
    drawCard(78, 6, bacB1, ""); drawCard(101, 6, bacB2, "");
    int pScore = getBacScore(bacP1, bacP2);
    int bScore = getBacScore(bacB1, bacB2);
    display.setCursor(55, 8); display.print(pScore);
    display.setCursor(67, 8); display.print(":");
    display.setCursor(55, 18); display.print(bScore);
    display.setCursor(52, 25);
    if (pScore > bScore) display.print("PLYR");
    else if (bScore > pScore) display.print("BNKR");
    else display.print("TIE");
  }
}

// --- HIGH-LOW ---
void revealNextCard() {
  if (curCard != 0) prevCard = curCard;
  curCard = random(1, 14);
  tone(buzzerPin, 1200, 80);
}

void runHighLow() {
  display.setTextSize(1);
  display.setCursor(0, 0); display.print("HI-LO");
  drawCard(30, 5, prevCard, "");
  display.setCursor(32, 23); display.print("OLD");
  drawCard(80, 5, curCard, "");
  display.setCursor(82, 23); display.print("NEW");
  if (curCard == 0) {
    display.setCursor(1, 15); display.print("PUSH");
    display.setCursor(1, 23); display.print("START");
  } else if (prevCard > 0) {
    display.setCursor(60, 10);
    if (curCard > prevCard) { display.print(">>"); display.setCursor(60, 20); display.print("HI"); }
    else if (curCard < prevCard) { display.print("<<"); display.setCursor(60, 20); display.print("LO"); }
    else { display.print("=="); display.setCursor(60, 20); display.print("EQ"); }
  }
}

// --- POMODORO ---
void runPomodoro() {
  if (!isPaused && millis() - lastTick >= 1000) {
    lastTick = millis();
    timeLeft--;
    if (timeLeft <= 0) {
      for(int i=0; i<3; i++) { tone(buzzerPin, 2500, 200); delay(300); }
      pomoState = (pomoState == WORK) ? BREAK : WORK;
      timeLeft = (pomoState == BREAK) ? 300 : 1500;
      isPaused = true;
    }
  }
  display.setTextSize(1); display.setCursor(0, 0);
  display.print(pomoState == WORK ? "WORK" : (pomoState == BREAK ? "BREAK" : "POMODORO"));
  if (isPaused && pomoState != IDLE) { display.setCursor(80, 0); display.print("[PAUSED]"); }
  int mins = timeLeft / 60; int secs = timeLeft % 60;
  display.setTextSize(2); display.setCursor(35, 10);
  if (mins < 10) display.print('0'); display.print(mins); display.print(':');
  if (secs < 10) display.print('0'); display.print(secs);
  display.fillRect(0, 30, map(timeLeft, 0, (pomoState == BREAK ? 300 : 1500), 0, 128), 2, SSD1306_WHITE);
}

// --- DICE ---
void rollDice() {
  for(int i=0; i<8; i++) {
    diceRoll = random(1, 7);
    display.clearDisplay(); runDice(); display.display();
    tone(buzzerPin, 1200 + (i*100), 30); delay(60 + (i * 10));
  }
}

void runDice() {
  display.setTextSize(1); display.setCursor(0, 0); display.print("DIGITAL DICE");
  if (diceRoll == 0) { display.setCursor(10, 15); display.print("Press START"); }
  else { display.setTextSize(3); display.setCursor(55, 8); display.print(diceRoll); }
}

// --- COLOR GAME ---
void rollColorDice() {
  for(int i=0; i<12; i++) {
    for(int j=0; j<3; j++) selectedColors[j] = random(0, 6);
    display.clearDisplay(); runColorGame(); display.display();
    tone(buzzerPin, 1000 + (i*150), 20); delay(40 + (i * 15));
  }
}

void runColorGame() {
  display.setTextSize(1); display.setCursor(30, 0); display.print("COLOR DICE");
  if (selectedColors[0] == -1) { display.setCursor(20, 18); display.print("READY TO ROLL..."); }
  else {
    for (int i = 0; i < 3; i++) {
      int x = 5 + (i * 42);
      display.drawRoundRect(x, 12, 36, 18, 4, SSD1306_WHITE);
      display.setCursor(x + 10, 17); display.print(colors[selectedColors[i]]);
    }
  }
}

// --- TIGER DRAGON ---
void rollTigerDragon() {
  for(int i=0; i<12; i++) {
    tigerCard = random(1, 14); dragonCard = random(1, 14);
    display.clearDisplay(); runTigerDragon(); display.display();
    tone(buzzerPin, 800 + (i*100), 20); delay(50 + (i * 10));
  }
}

void runTigerDragon() {
  display.setTextSize(1); display.setCursor(0, 0); display.print("TGR"); display.setCursor(110, 0); display.print("DRG");
  if (tigerCard == 0) { display.setCursor(35, 15); display.print("DEAL CARDS?"); }
  else {
    drawCard(30, 8, tigerCard, ""); drawCard(76, 8, dragonCard, "");
    if (tigerCard > dragonCard) { display.setCursor(0, 12); display.print("WIN"); }
    else if (dragonCard > tigerCard) { display.setCursor(110, 12); display.print("WIN"); }
    else { display.setCursor(57, 12); display.print("TIE"); }
  }
}