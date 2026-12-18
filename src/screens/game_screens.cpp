// Game screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"

namespace Screens {

// ============================================================================
// SNAKE GAME
// ============================================================================
#define SNAKE_MAX_LENGTH 400
#define SNAKE_GRID_W 24
#define SNAKE_GRID_H 24
#define SNAKE_CELL_SIZE 15

static int16_t snakeX[SNAKE_MAX_LENGTH];
static int16_t snakeY[SNAKE_MAX_LENGTH];
static uint16_t snakeLen = 3;
static int8_t snakeDir = 0; // 0=right, 1=down, 2=left, 3=up
static int16_t foodX = 5, foodY = 5;
static bool snakeGameOver = false;
static uint32_t snakeScore = 0;
static uint32_t snakeLastMove = 0;
static bool snakeInitialized = false;

void initSnakeGame() {
  snakeLen = 3;
  for (int i = 0; i < snakeLen; i++) {
    snakeX[i] = 10 - i;
    snakeY[i] = 12;
  }
  snakeDir = 0;
  foodX = random(1, SNAKE_GRID_W - 1);
  foodY = random(1, SNAKE_GRID_H - 1);
  snakeGameOver = false;
  snakeScore = 0;
  snakeLastMove = millis();
  snakeInitialized = true;
}

void updateSnakeGame() {
  if (snakeGameOver || millis() - snakeLastMove < 200) return;
  snakeLastMove = millis();
  
  // Move snake
  int16_t newX = snakeX[0];
  int16_t newY = snakeY[0];
  
  switch (snakeDir) {
    case 0: newX++; break;
    case 1: newY++; break;
    case 2: newX--; break;
    case 3: newY--; break;
  }
  
  // Check collision
  if (newX < 0 || newX >= SNAKE_GRID_W || newY < 0 || newY >= SNAKE_GRID_H) {
    snakeGameOver = true;
    return;
  }
  
  for (int i = 0; i < snakeLen; i++) {
    if (snakeX[i] == newX && snakeY[i] == newY) {
      snakeGameOver = true;
      return;
    }
  }
  
  // Move body
  for (int i = snakeLen - 1; i > 0; i--) {
    snakeX[i] = snakeX[i - 1];
    snakeY[i] = snakeY[i - 1];
  }
  snakeX[0] = newX;
  snakeY[0] = newY;
  
  // Check food
  if (newX == foodX && newY == foodY) {
    snakeLen++;
    snakeScore += 10;
    foodX = random(1, SNAKE_GRID_W - 1);
    foodY = random(1, SNAKE_GRID_H - 1);
  }
}

void drawSnake() {
  if (!snakeInitialized) initSnakeGame();
  
  updateSnakeGame();
  
  gfx->fillScreen(BLACK);
  
  // Grid
  for (int x = 0; x < SNAKE_GRID_W; x++) {
    for (int y = 0; y < SNAKE_GRID_H; y++) {
      gfx->drawRect(x * SNAKE_CELL_SIZE, y * SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, 0x1082);
    }
  }
  
  // Food
  gfx->fillRect(foodX * SNAKE_CELL_SIZE + 2, foodY * SNAKE_CELL_SIZE + 2, 
                SNAKE_CELL_SIZE - 4, SNAKE_CELL_SIZE - 4, RED);
  
  // Snake
  for (int i = 0; i < snakeLen; i++) {
    uint16_t color = (i == 0) ? GREEN : 0x07E0;
    gfx->fillRect(snakeX[i] * SNAKE_CELL_SIZE + 1, snakeY[i] * SNAKE_CELL_SIZE + 1,
                  SNAKE_CELL_SIZE - 2, SNAKE_CELL_SIZE - 2, color);
  }
  
  // Score
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(5, SNAKE_GRID_H * SNAKE_CELL_SIZE + 5);
  gfx->print("Score: ");
  gfx->print(snakeScore);
  
  if (snakeGameOver) {
    gfx->fillRect(80, 180, 250, 80, 0x2104);
    gfx->drawRect(80, 180, 250, 80, RED);
    gfx->setTextColor(RED, 0x2104);
    gfx->setTextSize(2);
    gfx->setCursor(140, 200);
    gfx->print("GAME OVER");
    gfx->setTextSize(1);
    gfx->setCursor(150, 230);
    gfx->print("Toque para reiniciar");
  }
  
  // Back button area (top right)
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(350, 5);
  gfx->print("BACK");
}

// ============================================================================
// 2048 GAME
// ============================================================================
#define G2048_SIZE 4
#define G2048_CELL 60

static uint16_t g2048Grid[G2048_SIZE][G2048_SIZE] = {0};
static uint32_t g2048Score = 0;
static bool g2048GameOver = false;
static bool g2048Won = false;
static bool g2048Initialized = false;

void init2048() {
  memset(g2048Grid, 0, sizeof(g2048Grid));
  g2048Score = 0;
  g2048GameOver = false;
  g2048Won = false;
  // Add two tiles
  for (int i = 0; i < 2; i++) add2048Tile();
  g2048Initialized = true;
}

void add2048Tile() {
  int empty[16][2];
  int count = 0;
  for (int y = 0; y < G2048_SIZE; y++) {
    for (int x = 0; x < G2048_SIZE; x++) {
      if (g2048Grid[y][x] == 0) {
        empty[count][0] = x;
        empty[count][1] = y;
        count++;
      }
    }
  }
  if (count > 0) {
    int idx = random(count);
    g2048Grid[empty[idx][1]][empty[idx][0]] = (random(10) < 9) ? 2 : 4;
  }
}

bool move2048(int dx, int dy) {
  bool moved = false;
  bool merged[G2048_SIZE][G2048_SIZE] = {false};
  
  int startX = dx > 0 ? G2048_SIZE - 1 : 0;
  int endX = dx > 0 ? -1 : G2048_SIZE;
  int stepX = dx > 0 ? -1 : 1;
  
  int startY = dy > 0 ? G2048_SIZE - 1 : 0;
  int endY = dy > 0 ? -1 : G2048_SIZE;
  int stepY = dy > 0 ? -1 : 1;
  
  for (int y = startY; y != endY; y += stepY) {
    for (int x = startX; x != endX; x += stepX) {
      if (g2048Grid[y][x] == 0) continue;
      
      int nx = x, ny = y;
      while (true) {
        int tx = nx + dx;
        int ty = ny + dy;
        if (tx < 0 || tx >= G2048_SIZE || ty < 0 || ty >= G2048_SIZE) break;
        if (g2048Grid[ty][tx] != 0) {
          if (g2048Grid[ty][tx] == g2048Grid[ny][nx] && !merged[ty][tx]) {
            g2048Grid[ty][tx] *= 2;
            g2048Score += g2048Grid[ty][tx];
            g2048Grid[ny][nx] = 0;
            merged[ty][tx] = true;
            moved = true;
            if (g2048Grid[ty][tx] == 2048) g2048Won = true;
          }
          break;
        }
        nx = tx; ny = ty;
        moved = true;
      }
      if (nx != x || ny != y) {
        g2048Grid[ny][nx] = g2048Grid[y][x];
        g2048Grid[y][x] = 0;
      }
    }
  }
  
  if (moved) add2048Tile();
  
  // Check game over
  g2048GameOver = true;
  for (int y = 0; y < G2048_SIZE; y++) {
    for (int x = 0; x < G2048_SIZE; x++) {
      if (g2048Grid[y][x] == 0) g2048GameOver = false;
      if (x > 0 && g2048Grid[y][x] == g2048Grid[y][x-1]) g2048GameOver = false;
      if (y > 0 && g2048Grid[y][x] == g2048Grid[y-1][x]) g2048GameOver = false;
    }
  }
  
  return moved;
}

uint16_t get2048Color(uint16_t val) {
  switch (val) {
    case 2: return 0xE71C; case 4: return 0xE73C; case 8: return 0xFD20;
    case 16: return 0xFD40; case 32: return 0xFD60; case 64: return 0xFD80;
    case 128: return 0xFD00; case 256: return 0xFC00; case 512: return 0xFC20;
    case 1024: return 0xFC40; case 2048: return 0xFC60; default: return 0x1082;
  }
}

void draw2048() {
  if (!g2048Initialized) init2048();
  
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(10, 10);
  gfx->print("2048");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(280, 10);
  gfx->print("Score: ");
  gfx->print(g2048Score);
  
  int startX = (LCD_WIDTH - G2048_SIZE * G2048_CELL) / 2;
  int startY = 50;
  
  for (int y = 0; y < G2048_SIZE; y++) {
    for (int x = 0; x < G2048_SIZE; x++) {
      int px = startX + x * G2048_CELL;
      int py = startY + y * G2048_CELL;
      
      uint16_t val = g2048Grid[y][x];
      uint16_t color = get2048Color(val);
      
      gfx->fillRoundRect(px, py, G2048_CELL - 4, G2048_CELL - 4, 6, color);
      
      if (val > 0) {
        gfx->setTextColor(val < 8 ? 0x7BEF : WHITE, color);
        gfx->setTextSize(val >= 1000 ? 1 : val >= 100 ? 2 : 3);
        int tx = px + (G2048_CELL - 4 - gfx->textWidth(String(val))) / 2;
        int ty = py + (G2048_CELL - 4 - gfx->fontHeight()) / 2;
        gfx->setCursor(tx, ty);
        gfx->print(val);
      }
    }
  }
  
  if (g2048Won && !g2048GameOver) {
    gfx->fillRect(80, 300, 250, 60, 0x2104);
    gfx->drawRect(80, 300, 250, 60, GREEN);
    gfx->setTextColor(GREEN, 0x2104);
    gfx->setTextSize(2);
    gfx->setCursor(140, 315);
    gfx->print("VOCÊ GANHOU!");
  }
  
  if (g2048GameOver) {
    gfx->fillRect(80, 300, 250, 60, 0x2104);
    gfx->drawRect(80, 300, 250, 60, RED);
    gfx->setTextColor(RED, 0x2104);
    gfx->setTextSize(2);
    gfx->setCursor(140, 315);
    gfx->print("GAME OVER");
  }
  
  // Controls hint
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(50, 400);
  gfx->print("Deslize: Cima/Baixo/Esquerda/Direita");
}

// ============================================================================
// BREAKOUT
// ============================================================================
#define BRICK_ROWS 5
#define BRICK_COLS 10
#define BRICK_W 35
#define BRICK_H 18

static float ballX = 120, ballY = 300;
static float ballVX = 3, ballVY = -4;
static float paddleX = 100;
static bool brickActive[BRICK_ROWS][BRICK_COLS];
static uint32_t breakoutScore = 0;
static bool breakoutGameOver = false;
static bool breakoutWon = false;
static bool breakoutInitialized = false;
static uint32_t breakoutLastUpdate = 0;

void initBreakout() {
  ballX = LCD_WIDTH / 2;
  ballY = 300;
  ballVX = (random(2) ? 3 : -3);
  ballVY = -4;
  paddleX = LCD_WIDTH / 2 - 40;
  breakoutScore = 0;
  breakoutGameOver = false;
  breakoutWon = false;
  
  for (int r = 0; r < BRICK_ROWS; r++) {
    for (int c = 0; c < BRICK_COLS; c++) {
      brickActive[r][c] = true;
    }
  }
  breakoutInitialized = true;
  breakoutLastUpdate = millis();
}

void updateBreakout() {
  if (breakoutGameOver || breakoutWon || millis() - breakoutLastUpdate < 16) return;
  breakoutLastUpdate = millis();
  
  // Move ball
  ballX += ballVX;
  ballY += ballVY;
  
  // Wall collisions
  if (ballX <= 5 || ballX >= LCD_WIDTH - 5) ballVX = -ballVX;
  if (ballY <= 5) ballVY = -ballVY;
  if (ballY > LCD_HEIGHT) {
    breakoutGameOver = true;
    return;
  }
  
  // Paddle collision
  if (ballY + 5 >= 350 && ballX >= paddleX && ballX <= paddleX + 80) {
    ballVY = -abs(ballVY);
    ballVX += (ballX - (paddleX + 40)) * 0.1;
  }
  
  // Brick collisions
  for (int r = 0; r < BRICK_ROWS; r++) {
    for (int c = 0; c < BRICK_COLS; c++) {
      if (!brickActive[r][c]) continue;
      
      int bx = c * BRICK_W + 15;
      int by = r * BRICK_H + 30;
      
      if (ballX + 5 >= bx && ballX - 5 <= bx + BRICK_W &&
          ballY + 5 >= by && ballY - 5 <= by + BRICK_H) {
        brickActive[r][c] = false;
        breakoutScore += 10;
        ballVY = -ballVY;
        
        bool allGone = true;
        for (int rr = 0; rr < BRICK_ROWS; rr++)
          for (int cc = 0; cc < BRICK_COLS; cc++)
            if (brickActive[rr][cc]) allGone = false;
        
        if (allGone) breakoutWon = true;
        return;
      }
    }
  }
}

void drawBreakout() {
  if (!breakoutInitialized) initBreakout();
  
  updateBreakout();
  
  gfx->fillScreen(BLACK);
  
  // Bricks
  uint16_t brickColors[BRICK_ROWS] = {RED, ORANGE, YELLOW, GREEN, TFT_CYAN};
  for (int r = 0; r < BRICK_ROWS; r++) {
    for (int c = 0; c < BRICK_COLS; c++) {
      if (brickActive[r][c]) {
        int bx = c * BRICK_W + 15;
        int by = r * BRICK_H + 30;
        gfx->fillRect(bx, by, BRICK_W - 2, BRICK_H - 2, brickColors[r]);
      }
    }
  }
  
  // Ball
  gfx->fillCircle(ballX, ballY, 5, WHITE);
  
  // Paddle
  gfx->fillRoundRect(paddleX, 350, 80, 10, 5, TFT_CYAN);
  
  // Score
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(10, 10);
  gfx->print("Score: ");
  gfx->print(breakoutScore);
  
  if (breakoutGameOver) {
    gfx->fillRect(80, 180, 250, 80, 0x2104);
    gfx->drawRect(80, 180, 250, 80, RED);
    gfx->setTextColor(RED, 0x2104);
    gfx->setTextSize(2);
    gfx->setCursor(140, 200);
    gfx->print("GAME OVER");
    gfx->setTextSize(1);
    gfx->setCursor(150, 230);
    gfx->print("Toque para reiniciar");
  }
  
  if (breakoutWon) {
    gfx->fillRect(80, 180, 250, 80, 0x2104);
    gfx->drawRect(80, 180, 250, 80, GREEN);
    gfx->setTextColor(GREEN, 0x2104);
    gfx->setTextSize(2);
    gfx->setCursor(140, 200);
    gfx->print("VITÓRIA!");
  }
}

// ============================================================================
// TAMAGOTCHI
// ============================================================================
static int8_t tamaHunger = 100;
static int8_t tamaHappiness = 100;
static int8_t tamaEnergy = 100;
static int8_t tamaHealth = 100;
static uint8_t tamaAge = 0;
static uint32_t tamaLastUpdate = 0;
static bool tamaInitialized = false;
static uint8_t tamaState = 0; // 0=idle, 1=happy, 2=sad, 3=sleep, 4=eat

void initTamagotchi() {
  tamaHunger = 100;
  tamaHappiness = 100;
  tamaEnergy = 100;
  tamaHealth = 100;
  tamaAge = 0;
  tamaState = 0;
  tamaLastUpdate = millis();
  tamaInitialized = true;
}

void updateTamagotchi() {
  if (millis() - tamaLastUpdate < 10000) return; // Every 10 seconds
  tamaLastUpdate = millis();
  
  tamaHunger = max(0, tamaHunger - 2);
  tamaHappiness = max(0, tamaHappiness - 1);
  tamaEnergy = max(0, tamaEnergy - 1);
  
  if (tamaHunger < 20 || tamaHappiness < 20) {
    tamaHealth = max(0, tamaHealth - 5);
  }
  
  if (tamaHealth == 0) {
    tamaState = 2; // dead/sad
  }
}

void drawTamagotchi() {
  // Animação de estado baseada no tempo e condições do pet
  static uint32_t lastAnim = 0;
  static int animState = 3;  // 0=com fome, 1=cançado, 2=entediado, 3=feliz
  if (millis() - lastAnim > 500) {
    lastAnim = millis();
    if (petHunger < 25) animState = 0;  // Com fome - pulso rápido
    else if (petEnergy < 25) animState = 1;  // Cansado - movimento lento
    else if (petHappiness < 25) animState = 2;  // Entediado - girando
    else animState = 3;  // Feliz - pulso suave
  }

  // Animação de movimento suave
  static float targetX = 205.0f, targetY = 169.0f;
  static float currentX = 205.0f, currentY = 169.0f;
  float step = 0.02f * (animState == 1 ? 1.5f : 1.0f);
  if (abs(targetX - currentX) > step) {
    currentX += (targetX - currentX) * step;
  }
  if (abs(targetY - currentY) > step) {
    currentY += (targetY - currentY) * step;
  }
  int petX = static_cast<int>(currentX);
  int petY = static_cast<int>(currentY);

  // Fundo animado baseado no estado
  lcd.fillScreen(TFT_BLACK);
  if (animState == 2) {  // Entediado - estrelas giratórias
    for (int i = 0; i < 6; i++) {
      int angle = (millis() / 200) + i * 60;
      int starX = 205 + 80 * cos(angle * DEG_TO_RAD);
      int starY = 150 + 80 * sin(angle * DEG_TO_RAD);
      lcd.fillCircle(starX, starY, 2, appearanceAccentColor());
    }
  }
  if (animState == 0) {  // Com fome - fundo vermelho pulsante
    int pulse = (millis() / 100) % 2 ? 5 : 0;
    lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, TFT_RED);
    lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, TFT_BLACK);
    lcd.drawCircle(petX, petY, 54 + pulse, TFT_RED);
  }

  // Desenhar pet com animação
  uint16_t petColor = petHappiness < 25 ? TFT_ORANGE : appearanceAccentColor();
  lcd.fillCircle(petX, petY, 54, petColor);
  lcd.fillCircle(petX - 20, petY - 20, 12, TFT_BLACK);
  lcd.fillCircle(petX + 20, petY - 20, 12, TFT_BLACK);
  lcd.fillCircle(petX, petY + 30, 8, TFT_BLACK);
  // Olhos animados (piscando)
  lcd.fillCircle(petX - 12, petY - 8, 3, TFT_WHITE);
  lcd.fillCircle(petX + 12, petY - 8, 3, TFT_WHITE);
  // Boca animada (pulso)
  int mouthSize = 8 + sin(millis() * 0.02f) * 4;
  lcd.drawArc(petX, petY + 10, 10, 0, 180, TFT_WHITE);

  // Efeitos de estado específicos
  if (animState == 0) {  // Com fome - ícone de comida
    lcd.drawCircle(petX + 30, petY - 30, 8, TFT_YELLOW);
    lcd.drawLine(petX + 35, petY - 30, petX + 45, petY - 25, TFT_YELLOW);
    lcd.drawLine(petX + 35, petY - 25, petX + 45, petY - 20, TFT_YELLOW);
  }
  if (animState == 1) {  // Cansado - ícone de lua
    lcd.fillCircle(petX - 30, petY - 30, 8, TFT_LIGHTGREY);
    lcd.drawArc(petX - 30, petY - 30, 6, 0, 180, TFT_LIGHTGREY);
  }

  // Nome e estatísticas com animação
  lcd.setTextColor(TFT_WHITE, BLACK);
  lcd.setTextSize(2);
  lcd.setCursor(140, 230);
  lcd.print("Pet:");
  lcd.setCursor(140, 255);
  lcd.print("H:"); lcd.print(petHunger); lcd.print("% | E:"); lcd.print(petEnergy); lcd.print("%");
  lcd.setCursor(140, 280);
  lcd.print("Alegria: "); lcd.print(petHappiness);

  // Botões de interação animados
  static const char* const actions[] = {"ALIMENTAR", "BRINCAR", "DORMIR"};
  for (int i = 0; i < 3; i++) {
    int buttonY = 330 + i * 50;
    uint16_t buttonColor = (touchY >= buttonY && touchY <= buttonY + 40) ? appearanceAccentColor() : 0x1082;
    lcd.fillRoundRect(20, buttonY, 370, 40, 12, buttonColor);
    lcd.drawRoundRect(20, buttonY, 370, 40, 12, TFT_WHITE);
    lcd.setTextColor(TFT_WHITE, buttonColor);
    lcd.setTextSize(1);
    lcd.setCursor(170, buttonY + 12);
    lcd.print(actions[i]);
    // Efeito de hover
    if (buttonColor == appearanceAccentColor()) {
      lcd.setCursor(20, buttonY + 30);
      lcd.print(" >");
    }
  }
}
  // Animação de estado baseada no tempo
  static uint32_t lastAnim = 0;
  if (millis() - lastAnim > 500) {
    lastAnim = millis();
    // Ciclo de animação básico
    if (petHunger < 25) animState = 0;  // Com fome - pulso rápido
    else if (petEnergy < 25) animState = 1;  // Cansado - movimento lento
    else if (petHappiness < 25) animState = 2;  // Entediado - girando
    else animState = 3;  // Feliz - pulso suave
  }

  // Animação de movimento suave
  static float targetX = 205.0f, targetY = 169.0f;
  static float currentX = 205.0f, currentY = 169.0f;
  float step = 0.02f * (animState == 1 ? 1.5f : 1.0f);
  if (abs(targetX - currentX) > step) {
    currentX += (targetX - currentX) * step;
  }
  if (abs(targetY - currentY) > step) {
    currentY += (targetY - currentY) * step;
  }
  int petX = static_cast<int>(currentX);
  int petY = static_cast<int>(currentY);

  // Fundo animado
  lcd.fillScreen(TFT_BLACK);
  if (animState == 2) {  // Entediado - estrelas giratórias
    for (int i = 0; i < 6; i++) {
      int angle = (millis() / 200) + i * 60;
      int starX = 205 + 80 * cos(angle * DEG_TO_RAD);
      int starY = 150 + 80 * sin(angle * DEG_TO_RAD);
      lcd.fillCircle(starX, starY, 2, appearanceAccentColor());
    }
  }

  // Desenhar pet com animação
  uint16_t petColor = petHappiness < 25 ? TFT_ORANGE : appearanceAccentColor();
  lcd.fillCircle(petX, petY, 54, petColor);
  lcd.fillCircle(petX - 20, petY - 20, 12, TFT_BLACK);
  lcd.fillCircle(petX + 20, petY - 20, 12, TFT_BLACK);
  lcd.fillCircle(petX, petY + 30, 8, TFT_BLACK);
  // Olhos animados
  lcd.fillCircle(petX - 12, petY - 8, 3, TFT_WHITE);
  lcd.fillCircle(petX + 12, petY - 8, 3, TFT_WHITE);
  // Boca animada (pulso)
  int mouthSize = 8 + sin(millis() * 0.02f) * 4;
  lcd.drawArc(petX, petY + 10, 10, 0, 180, TFT_WHITE);

  // Efeitos de estado
  if (petHunger < 25) {
    // Pulsing effect when hungry
    int pulse = (millis() / 100) % 2 ? 5 : 0;
    lcd.drawCircle(petX, petY, 54 + pulse, TFT_RED);
  }
  if (petEnergy < 25) {
    // Sleep animation - stars falling
    static int starDrop = 0;
    starDrop = (starDrop + 1) % 20;
    for (int i = 0; i < 3; i++) {
      int starY = petY - 40 + (i * 10);
      int starX = petX + (i * 20 - 10);
      lcd.fillCircle(starX, starY, 1, TFT_LIGHTGREY);
    }
  }

  // Nome e estatísticas com animação
  lcd.setTextColor(TFT_WHITE, BLACK);
  lcd.setTextSize(2);
  lcd.setCursor(140, 230);
  lcd.print("Pet:");
  lcd.setCursor(140, 255);
  lcd.print("H:"); lcd.print(petHunger); lcd.print("% | E:"); lcd.print(petEnergy); lcd.print("%");
  lcd.setCursor(140, 280);
  lcd.print("Alegria: "); lcd.print(petHappiness);

  // Botões de interação animados
  static const char* const actions[] = {"ALIMENTAR", "BRINCAR", "DORMIR"};
  for (int i = 0; i < 3; i++) {
    int buttonY = 330 + i * 50;
    uint16_t buttonColor = (touchY >= buttonY && touchY <= buttonY + 40) ? appearanceAccentColor() : 0x1082;
    lcd.fillRoundRect(20, buttonY, 370, 40, 12, buttonColor);
    lcd.drawRoundRect(20, buttonY, 370, 40, 12, TFT_WHITE);
    lcd.setTextColor(TFT_WHITE, buttonColor);
    lcd.setTextSize(1);
    lcd.setCursor(170, buttonY + 12);
    lcd.print(actions[i]);
  }
}
  if (!tamaInitialized) initTamagotchi();
  
  updateTamagotchi();
  
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 10);
  gfx->print("Tamagotchi");
  
  // Pet sprite (simple)
  int cx = LCD_WIDTH / 2, cy = 160;
  
  uint16_t bodyColor = TFT_PINK;
  if (tamaState == 2) bodyColor = DARKGREY;
  else if (tamaState == 3) bodyColor = TFT_BLUE;
  
  // Body
  gfx->fillCircle(cx, cy, 40, bodyColor);
  gfx->fillCircle(cx - 15, cy - 10, 8, WHITE); // eyes
  gfx->fillCircle(cx + 15, cy - 10, 8, WHITE);
  gfx->fillCircle(cx - 15, cy - 10, 4, BLACK);
  gfx->fillCircle(cx + 15, cy - 10, 4, BLACK);
  
  // Mouth based on state
  if (tamaState == 1) { // happy
    gfx->drawLine(cx - 10, cy + 10, cx, cy + 20, BLACK);
    gfx->drawLine(cx, cy + 20, cx + 10, cy + 10, BLACK);
  } else if (tamaState == 2) { // sad
    gfx->drawLine(cx - 10, cy + 20, cx, cy + 10, BLACK);
    gfx->drawLine(cx, cy + 10, cx + 10, cy + 20, BLACK);
  } else if (tamaState == 3) { // sleep
    gfx->drawLine(cx - 10, cy + 15, cx + 10, cy + 15, BLACK);
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(cx + 25, cy - 20);
    gfx->print("Zzz");
  } else { // neutral
    gfx->drawLine(cx - 10, cy + 15, cx + 10, cy + 15, BLACK);
  }
  
  // Stats bars
  struct { const char* label; int8_t* val; uint16_t color; } stats[] = {
    {"Fome", &tamaHunger, RED},
    {"Felicidade", &tamaHappiness, YELLOW},
    {"Energia", &tamaEnergy, TFT_CYAN},
    {"Saude", &tamaHealth, GREEN}
  };
  
  for (int i = 0; i < 4; i++) {
    int y = 240 + i * 40;
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(30, y);
    gfx->print(stats[i].label);
    gfx->drawRect(100, y + 2, 200, 12, DARKGREY);
    gfx->fillRect(102, y + 4, (*stats[i].val) * 196 / 100, 8, stats[i].color);
    gfx->setCursor(310, y);
    gfx->print(*stats[i].val);
    gfx->print("%");
  }
  
  // Action buttons
  drawButton(20, 400, 70, 40, "COMER", 0x1082, WHITE, RED);
  drawButton(100, 400, 70, 40, "BRINCAR", 0x1082, WHITE, YELLOW);
  drawButton(180, 400, 70, 40, "DORMIR", 0x1082, WHITE, TFT_BLUE);
  drawButton(260, 400, 70, 40, "REMEDIO", 0x1082, WHITE, GREEN);
  
  // Back
  drawButton(20, 450, 120, 40, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// DICE
// ============================================================================
static int diceResult = 1;
static bool diceRolling = false;
static uint32_t diceRollStart = 0;

void drawDice() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(160, 20);
  gfx->print("Dados");
  
  if (diceRolling) {
    if (millis() - diceRollStart < 1000) {
      diceResult = random(1, 7);
    } else {
      diceRolling = false;
      vibrate(50);
    }
  }
  
  // Draw die
  int cx = LCD_WIDTH / 2, cy = 200, size = 100;
  gfx->fillRoundRect(cx - size/2, cy - size/2, size, size, 10, WHITE);
  gfx->drawRoundRect(cx - size/2, cy - size/2, size, size, 10, BLACK);
  
  // Dots
  uint16_t dotColor = BLACK;
  int dots[7][2] = {
    {cx, cy}, // 1
    {cx - 20, cy - 20, cx + 20, cy + 20}, // 2
    {cx - 20, cy - 20, cx, cy, cx + 20, cy + 20}, // 3
    {cx - 20, cy - 20, cx + 20, cy - 20, cx - 20, cy + 20, cx + 20, cy + 20}, // 4
    {cx - 20, cy - 20, cx + 20, cy - 20, cx, cy, cx - 20, cy + 20, cx + 20, cy + 20}, // 5
    {cx - 20, cy - 20, cx + 20, cy - 20, cx - 20, cy, cx + 20, cy, cx - 20, cy + 20, cx + 20, cy + 20} // 6
  };
  
  int* d = dots[diceResult - 1];
  int count = diceResult * 2;
  for (int i = 0; i < count; i += 2) {
    gfx->fillCircle(d[i], d[i+1], 8, dotColor);
  }
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(3);
  gfx->setCursor(cx - 15, cy + 80);
  gfx->print(diceResult);
  
  drawButton(100, 350, 210, 60, diceRolling ? "ROlando..." : "RODAR", 
             diceRolling ? 0x1082 : 0x2104, WHITE, diceRolling ? DARKGREY : GREEN);
  
  // Multiple dice
  drawButton(30, 420, 80, 40, "1d6", 0x1082, WHITE, appearanceAccentColor());
  drawButton(120, 420, 80, 40, "2d6", 0x1082, WHITE, appearanceAccentColor());
  drawButton(210, 420, 80, 40, "1d20", 0x1082, WHITE, appearanceAccentColor());
  drawButton(300, 420, 80, 40, "1d100", 0x1082, WHITE, appearanceAccentColor());
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// PASSWORD GENERATOR
// ============================================================================
static String genPassword = "";
static uint8_t genPassLen = 12;
static bool genUpper = true, genLower = true, genNumbers = true, genSymbols = false;

void generatePassword() {
  const char* upper = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  const char* lower = "abcdefghijklmnopqrstuvwxyz";
  const char* nums = "0123456789";
  const char* syms = "!@#$%^&*()_+-=[]{}|;:,.<>?";
  
  String charset = "";
  if (genUpper) charset += upper;
  if (genLower) charset += lower;
  if (genNumbers) charset += nums;
  if (genSymbols) charset += syms;
  
  if (charset.length() == 0) {
    genPassword = "Selecione opcoes";
    return;
  }
  
  genPassword = "";
  for (int i = 0; i < genPassLen; i++) {
    genPassword += charset[random(charset.length())];
  }
}

void drawPasswordGen() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 20);
  gfx->print("Gerador Senha");
  
  // Options
  drawButton(20, 60, 170, 40, genUpper ? "[X] Maiusculas" : "[ ] Maiusculas", 0x1082, WHITE, genUpper ? GREEN : DARKGREY);
  drawButton(220, 60, 170, 40, genLower ? "[X] Minusculas" : "[ ] Minusculas", 0x1082, WHITE, genLower ? GREEN : DARKGREY);
  drawButton(20, 110, 170, 40, genNumbers ? "[X] Numeros" : "[ ] Numeros", 0x1082, WHITE, genNumbers ? GREEN : DARKGREY);
  drawButton(220, 110, 170, 40, genSymbols ? "[X] Simbolos" : "[ ] Simbolos", 0x1082, WHITE, genSymbols ? GREEN : DARKGREY);
  
  // Length
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 170);
  gfx->print("Tamanho: ");
  gfx->print(genPassLen);
  
  drawButton(20, 190, 80, 40, "-", 0x1082, WHITE, appearanceAccentColor());
  drawButton(110, 190, 80, 40, "+", 0x1082, WHITE, appearanceAccentColor());
  
  // Generate
  drawButton(20, 250, 370, 50, "GERAR SENHA", 0x2104, WHITE, GREEN);
  
  // Result
  gfx->fillRoundRect(20, 320, 370, 60, 10, 0x1082);
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(30, 335);
  gfx->print(genPassword.length() > 0 ? genPassword : "Toque em GERAR SENHA");
  
  // Copy indicator
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(20, 390);
  gfx->print("Senha gerada localmente");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens