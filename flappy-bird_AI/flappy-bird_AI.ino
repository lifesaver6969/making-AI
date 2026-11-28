/*this code is for training a nurral network for playing flappy bird on a ESP8266 NodeMCU*/


#include <Wire.h>
#include <ESP8266WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_W 128
#define SCREEN_H 64
#define OLED_ADDR 0x3C

// Dedicated top bar for HUD; game runs below y = 17
#define HUD_H    16
#define GAME_TOP (HUD_H + 1)
#define GAME_H   (SCREEN_H - GAME_TOP)

Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);

// --- Game & AI Settings ---
#define NUM_BIRDS 350
#define BIRD_X    24
#define PIPE_W    14
#define PIPE_GAP  18
#define NUM_PIPES 2
#define WIN_SCORE 5000

const float GRAVITY  = 0.28f;
const float FLAP_VEL = -2.4f;
const float PIPE_SPD = 1.6f;

struct Pipe {
  float x;
  float gapY;
  bool scored;
};

struct Bird {
  float y, vy;
  int fitness;
  bool alive;
  // 4 -> 5 -> 1 Neural Network
  float w1[5][4];
  float b1[5];
  float w2[5];
  float b2;
};

Bird birds[NUM_BIRDS];
Pipe pipes[NUM_PIPES];

int generation = 1;
int score = 0;

bool gameWon = false;
int winnerIdx = 0;
int winPage = 0;
unsigned long lastPageSwitch = 0;

// --- Helpers ---
float randFloat(float low, float high) {
  return low + (random(0, 10001) / 10000.0f) * (high - low);
}

void randomizeBrain(Bird &b) {
  for (int i = 0; i < 5; i++) {
    for (int j = 0; j < 4; j++) b.w1[i][j] = randFloat(-1.0f, 1.0f);
    b.b1[i] = randFloat(-1.0f, 1.0f);
    b.w2[i] = randFloat(-1.0f, 1.0f);
  }
  b.b2 = randFloat(-1.0f, 1.0f);
}

bool shouldFlap(const Bird &b, float dx, float dy) {
  float in[4] = {
    (b.y - GAME_TOP) / (float)GAME_H,
    b.vy / 4.0f,
    dx / (float)SCREEN_W,
    dy / (float)GAME_H
  };

  float out = b.b2;
  for (int i = 0; i < 5; i++) {
    float sum = b.b1[i];
    for (int j = 0; j < 4; j++) {
      sum += in[j] * b.w1[i][j];
    }
    if (sum > 0.0f) {
      out += sum * b.w2[i];
    }
  }
  return out > 0.0f;
}

void resetPipes() {
  for (int i = 0; i < NUM_PIPES; i++) {
    pipes[i].x = SCREEN_W + i * 70;
    pipes[i].gapY = random(GAME_TOP + 12, SCREEN_H - 12);
    pipes[i].scored = false;
  }
  score = 0;
}

void resetBirdsState() {
  for (int i = 0; i < NUM_BIRDS; i++) {
    birds[i].y = GAME_TOP + GAME_H / 2.0f;
    birds[i].vy = 0.0f;
    birds[i].fitness = 0;
    birds[i].alive = true;
  }
}

void mutateWeight(float &w) {
  if (random(0, 100) < 15) {
    w += randFloat(-0.35f, 0.35f);
  }
}

void nextGeneration() {
  int best1 = 0, best2 = 1;
  if (birds[best2].fitness > birds[best1].fitness) {
    int tmp = best1; best1 = best2; best2 = tmp;
  }
  for (int i = 2; i < NUM_BIRDS; i++) {
    if (birds[i].fitness > birds[best1].fitness) {
      best2 = best1;
      best1 = i;
    } else if (birds[i].fitness > birds[best2].fitness) {
      best2 = i;
    }
  }

  Bird parent1 = birds[best1];
  Bird parent2 = birds[best2];

  birds[0] = parent1;
  birds[1] = parent2;

  for (int i = 2; i < NUM_BIRDS; i++) {
    birds[i] = (i % 2 == 0) ? parent1 : parent2;
    for (int h = 0; h < 5; h++) {
      for (int j = 0; j < 4; j++) mutateWeight(birds[i].w1[h][j]);
      mutateWeight(birds[i].b1[h]);
      mutateWeight(birds[i].w2[h]);
    }
    mutateWeight(birds[i].b2);
  }

  generation++;
  resetPipes();
  resetBirdsState();
}

void printWeightsToSerial(const Bird &b) {
  Serial.println("\n=== WINNER REACHED 1000! ===");
  Serial.printf("Generation: %d\n", generation);
  Serial.println("float w1[5][4] = {");
  for (int i = 0; i < 5; i++) {
    Serial.printf("  {%.3ff, %.3ff, %.3ff, %.3ff}%s\n",
      b.w1[i][0], b.w1[i][1], b.w1[i][2], b.w1[i][3], (i < 4 ? "," : ""));
  }
  Serial.println("};");
  Serial.printf("float b1[5] = {%.3ff, %.3ff, %.3ff, %.3ff, %.3ff};\n",
    b.b1[0], b.b1[1], b.b1[2], b.b1[3], b.b1[4]);
  Serial.printf("float w2[5] = {%.3ff, %.3ff, %.3ff, %.3ff, %.3ff};\n",
    b.w2[0], b.w2[1], b.w2[2], b.w2[3], b.w2[4]);
  Serial.printf("float b2 = %.3ff;\n", b.b2);
}

void drawWinScreen(const Bird &b) {
  if (millis() - lastPageSwitch > 4000) {
    winPage = (winPage + 1) % 3;
    lastPageSwitch = millis();
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // Header
  display.setCursor(0, 0);
  display.printf("WIN! S:%d G:%d [%d/3]", score, generation, winPage + 1);
  display.drawFastHLine(0, 9, SCREEN_W, SSD1306_WHITE);

  if (winPage == 0) {
    // Hidden neurons 0, 1, 2 weights
    for (int i = 0; i < 3; i++) {
      int y = 12 + i * 17;
      display.setCursor(0, y);
      display.printf("H%d:%5.2f %5.2f", i, b.w1[i][0], b.w1[i][1]);
      display.setCursor(18, y + 8);
      display.printf("%5.2f %5.2f", b.w1[i][2], b.w1[i][3]);
    }
  } else if (winPage == 1) {
    // Hidden neurons 3, 4 weights + B1
    for (int i = 3; i < 5; i++) {
      int y = 12 + (i - 3) * 17;
      display.setCursor(0, y);
      display.printf("H%d:%5.2f %5.2f", i, b.w1[i][0], b.w1[i][1]);
      display.setCursor(18, y + 8);
      display.printf("%5.2f %5.2f", b.w1[i][2], b.w1[i][3]);
    }
    display.setCursor(0, 47);
    display.printf("B1:%.2f %.2f %.2f", b.b1[0], b.b1[1], b.b1[2]);
    display.setCursor(18, 55);
    display.printf("%.2f %.2f", b.b1[3], b.b1[4]);
  } else {
    // Output layer weights W2 and bias B2
    display.setCursor(0, 14);
    display.println("Output W2:");
    display.setCursor(0, 24);
    display.printf("%.2f %.2f %.2f", b.w2[0], b.w2[1], b.w2[2]);
    display.setCursor(0, 34);
    display.printf("%.2f %.2f", b.w2[3], b.w2[4]);
    display.setCursor(0, 48);
    display.printf("Output B2: %.2f", b.b2);
  }

  display.display();
}

void setup() {
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();
  delay(1);

  Serial.begin(115200);
  randomSeed(analogRead(A0) ^ micros());

  Wire.begin();
  Wire.setClock(400000);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    while (true) { delay(100); }
  }

  display.setTextColor(SSD1306_WHITE);

  for (int i = 0; i < NUM_BIRDS; i++) {
    randomizeBrain(birds[i]);
  }
  resetPipes();
  resetBirdsState();
}

void loop() {
  // If a bird won, stop the game and cycle through its weights
  if (gameWon) {
    drawWinScreen(birds[winnerIdx]);
    delay(50);
    yield();
    return;
  }

  // 1. Update pipes & score (+1 per pipe cleared)
  for (int i = 0; i < NUM_PIPES; i++) {
    pipes[i].x -= PIPE_SPD;
    if (!pipes[i].scored && pipes[i].x + PIPE_W < BIRD_X) {
      pipes[i].scored = true;
      score++;
    }
    if (pipes[i].x < -PIPE_W) {
      pipes[i].x += NUM_PIPES * 70;
      pipes[i].gapY = random(GAME_TOP + 12, SCREEN_H - 12);
      pipes[i].scored = false;
    }
  }

  // 2. Find closest upcoming pipe
  int nextIdx = 0;
  float minDist = 9999.0f;
  for (int i = 0; i < NUM_PIPES; i++) {
    float d = (pipes[i].x + PIPE_W) - BIRD_X;
    if (d >= 0 && d < minDist) {
      minDist = d;
      nextIdx = i;
    }
  }

  Pipe &np = pipes[nextIdx];
  float dx = np.x - BIRD_X;

  // 3. Update all 100 birds
  int aliveCount = 0;
  int firstAlive = -1;
  for (int i = 0; i < NUM_BIRDS; i++) {
    if (!birds[i].alive) continue;

    float dy = np.gapY - birds[i].y;
    if (shouldFlap(birds[i], dx, dy)) {
      birds[i].vy = FLAP_VEL;
    }

    birds[i].vy += GRAVITY;
    birds[i].y  += birds[i].vy;
    birds[i].fitness++;

    // Ceiling / floor collision
    if (birds[i].y < GAME_TOP + 1 || birds[i].y > SCREEN_H - 2) {
      birds[i].alive = false;
      continue;
    }

    // Pipe collision
    if (BIRD_X + 2 >= np.x && BIRD_X <= np.x + PIPE_W) {
      if (birds[i].y < np.gapY - PIPE_GAP / 2.0f ||
          birds[i].y + 2 > np.gapY + PIPE_GAP / 2.0f) {
        birds[i].alive = false;
        continue;
      }
    }

    if (firstAlive == -1) firstAlive = i;
    aliveCount++;
  }

  // Check win condition (score reaches 1000 while at least one bird is alive)
  if (aliveCount > 0 && score >= WIN_SCORE) {
    gameWon = true;
    winnerIdx = firstAlive;
    lastPageSwitch = millis();
    printWeightsToSerial(birds[winnerIdx]);
    drawWinScreen(birds[winnerIdx]);
    return;
  }

  if (aliveCount == 0) {
    nextGeneration();
    yield();
    return;
  }

  // 4. Draw frame to OLED
  display.clearDisplay();

  // Top HUD: Big G & A on left/middle, stacked S + score on right
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.print("G"); display.print(generation);

  display.setCursor(50, 0);
  display.print("A"); display.print(aliveCount);

  display.setTextSize(2);
  display.setCursor(102, 0);
  display.print(score);
  //display.setCursor(102, 8);
  //display.print(score);

  // Divider line
  display.drawFastHLine(0, HUD_H, SCREEN_W, SSD1306_WHITE);

  // Draw pipes below HUD
  for (int i = 0; i < NUM_PIPES; i++) {
    int px = (int)pipes[i].x;
    int topBottom = (int)(pipes[i].gapY - PIPE_GAP / 2.0f);
    int botTop    = (int)(pipes[i].gapY + PIPE_GAP / 2.0f);

    if (topBottom > GAME_TOP) {
      display.fillRect(px, GAME_TOP, PIPE_W, topBottom - GAME_TOP, SSD1306_WHITE);
    }
    if (botTop < SCREEN_H) {
      display.fillRect(px, botTop, PIPE_W, SCREEN_H - botTop, SSD1306_WHITE);
    }
  }

  // Draw alive birds
  for (int i = 0; i < NUM_BIRDS; i++) {
    if (birds[i].alive) {
      display.fillRect(BIRD_X, (int)birds[i].y, 2, 2, SSD1306_WHITE);
    }
  }

  display.display();
  yield();
}