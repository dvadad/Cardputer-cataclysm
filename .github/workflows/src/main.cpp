
#include <M5Cardputer.h>
#include <Preferences.h>
#include <ctype.h>

// =====================================================
// CARDACLYSM v0.2
// Infinite procedural survival world
// M5Stack Cardputer ADV / ESP32-S3
// =====================================================

Preferences prefs;

static const int SCREEN_W = 240;
static const int SCREEN_H = 135;
static const int TILE_W = 10;
static const int TILE_H = 10;
static const int VIEW_W = 24;
static const int VIEW_H = 9;

struct Player {
  int32_t x = 0;
  int32_t y = 0;
  int hp = 100;
  int hunger = 100;
  int thirst = 100;
};

struct Zombie {
  int32_t x;
  int32_t y;
  int hp;
  bool alive;
};

Player player;
Zombie zombies[18];

char keyUp = 'w';
char keyDown = 's';
char keyLeft = 'a';
char keyRight = 'd';

bool settingsOpen = false;
bool inventoryOpen = false;
bool assigningKey = false;
int selectedSetting = 0;
int turnCount = 0;

uint32_t worldSeed = 734921;

// -----------------------------------------------------
// Deterministic world generator
// -----------------------------------------------------

uint32_t hash2(int32_t x, int32_t y) {
  uint32_t h = worldSeed;
  h ^= (uint32_t)x * 0x9E3779B1UL;
  h ^= (uint32_t)y * 0x85EBCA77UL;
  h ^= h >> 16;
  h *= 0x7FEB352DUL;
  h ^= h >> 15;
  h *= 0x846CA68BUL;
  h ^= h >> 16;
  return h;
}

int positiveMod(int a, int b) {
  int r = a % b;
  return r < 0 ? r + b : r;
}

int floorDiv(int a, int b) {
  int q = a / b;
  int r = a % b;
  if (r < 0) q--;
  return q;
}

// Tile types:
// . ground
// # wall
// = window
// + door
// : road
// T tree
// S shop
// Z zombie spawn location
// ~ grass

char getTile(int32_t wx, int32_t wy) {
  int bx = floorDiv(wx, 16);
  int by = floorDiv(wy, 16);

  int lx = positiveMod(wx, 16);
  int ly = positiveMod(wy, 16);

  uint32_t h = hash2(bx, by);
  int district = h % 10;

  // Main roads
  if (lx <= 1 || ly <= 1) return ':';

  // Parks
  if (district == 0 || district == 1) {
    uint32_t t = hash2(wx, wy);
    if (t % 7 == 0) return 'T';
    return '~';
  }

  // Building area
  if (lx >= 4 && lx <= 13 &&
      ly >= 4 && ly <= 13) {

    // Building walls
    if (lx == 4 || lx == 13 ||
        ly == 4 || ly == 13) {

      // Windows
      if ((ly == 4 || ly == 13) &&
          (lx == 7 || lx == 10)) return '=';

      // Entrance
      if (lx == 8 && ly == 13) return '+';

      return '#';
    }

    // Shop interior
    if (district == 2 &&
        lx == 8 && ly == 8) return 'S';

    return '.';
  }

  // Zombie spawn points
  if (hash2(wx, wy) % 113 == 0) return 'Z';

  return '.';
}

bool isBlocked(int32_t x, int32_t y) {
  char t = getTile(x, y);
  return t == '#' || t == '=' || t == 'T';
}

// -----------------------------------------------------
// Zombie system
// -----------------------------------------------------

bool zombieAt(int32_t x, int32_t y) {
  for (int i = 0; i < 18; i++) {
    if (zombies[i].alive &&
        zombies[i].x == x &&
        zombies[i].y == y) return true;
  }
  return false;
}

void spawnZombies() {
  for (int dy = -12; dy <= 12; dy++) {
    for (int dx = -12; dx <= 12; dx++) {
      int32_t x = player.x + dx;
      int32_t y = player.y + dy;

      if (abs(dx) + abs(dy) < 5) continue;
      if (getTile(x, y) != 'Z') continue;
      if (isBlocked(x, y) || zombieAt(x, y)) continue;

      for (int i = 0; i < 18; i++) {
        if (!zombies[i].alive) {
          zombies[i] = {x, y, 20, true};
          break;
        }
      }
    }
  }
}

void zombieTurn() {
  for (int i = 0; i < 18; i++) {
    if (!zombies[i].alive) continue;

    int dx = player.x - zombies[i].x;
    int dy = player.y - zombies[i].y;

    int distance = abs(dx) + abs(dy);

    if (distance <= 1) {
      player.hp -= 5;
      if (player.hp < 0) player.hp = 0;
      continue;
    }

    if (distance > 9) continue;

    int32_t nx = zombies[i].x;
    int32_t ny = zombies[i].y;

    if (abs(dx) > abs(dy)) {
      nx += dx > 0 ? 1 : -1;
    } else {
      ny += dy > 0 ? 1 : -1;
    }

    if (!isBlocked(nx, ny) &&
        !zombieAt(nx, ny) &&
        !(nx == player.x && ny == player.y)) {
      zombies[i].x = nx;
      zombies[i].y = ny;
    }
  }
}

// -----------------------------------------------------
// Player movement
// -----------------------------------------------------

void nextTurn() {
  turnCount++;

  if (turnCount % 5 == 0) {
    player.hunger--;
    player.thirst--;

    if (player.hunger < 0) player.hunger = 0;
    if (player.thirst < 0) player.thirst = 0;
  }

  if (player.hunger == 0 || player.thirst == 0) {
    if (turnCount % 3 == 0 && player.hp > 0) {
      player.hp--;
    }
  }

  spawnZombies();
  zombieTurn();
}

void movePlayer(int dx, int dy) {
  if (player.hp <= 0) return;

  int32_t nx = player.x + dx;
  int32_t ny = player.y + dy;

  if (isBlocked(nx, ny)) return;

  if (zombieAt(nx, ny)) {
    for (int i = 0; i < 18; i++) {
      if (zombies[i].alive &&
          zombies[i].x == nx &&
          zombies[i].y == ny) {
        zombies[i].hp -= 10;
        if (zombies[i].hp <= 0) {
          zombies[i].alive = false;
        }
        break;
      }
    }
    nextTurn();
    return;
  }

  player.x = nx;
  player.y = ny;

  nextTurn();
}

// -----------------------------------------------------
// Save key bindings
// -----------------------------------------------------

void loadSettings() {
  prefs.begin("cardaclysm", false);

  keyUp = prefs.getChar("up", 'w');
  keyDown = prefs.getChar("down", 's');
  keyLeft = prefs.getChar("left", 'a');
  keyRight = prefs.getChar("right", 'd');
}

void saveSettings() {
  prefs.putChar("up", keyUp);
  prefs.putChar("down", keyDown);
  prefs.putChar("left", keyLeft);
  prefs.putChar("right", keyRight);
}

// -----------------------------------------------------
// Drawing
// -----------------------------------------------------

uint16_t tileColor(char t) {
  switch (t) {
    case '#': return TFT_LIGHTGREY;
    case '=': return TFT_CYAN;
    case '+': return TFT_YELLOW;
    case ':': return TFT_DARKGREY;
    case 'T': return TFT_GREEN;
    case 'S': return TFT_ORANGE;
    case 'Z': return TFT_RED;
    case '~': return TFT_DARKGREEN;
    default: return TFT_WHITE;
  }
}

void drawWorld() {
  auto &d = M5Cardputer.Display;

  d.fillScreen(TFT_BLACK);
  d.setTextSize(1);

  d.setTextColor(TFT_WHITE);
  d.drawString("CARDACLYSM", 2, 1);

  d.setTextColor(TFT_RED);
  d.drawString("HP:" + String(player.hp), 100, 1);

  d.setTextColor(TFT_YELLOW);
  d.drawString("F:" + String(player.hunger), 155, 1);

  d.setTextColor(TFT_CYAN);
  d.drawString("W:" + String(player.thirst), 195, 1);

  int32_t startX = player.x - VIEW_W / 2;
  int32_t startY = player.y - VIEW_H / 2;

  for (int y = 0; y < VIEW_H; y++) {
    for (int x = 0; x < VIEW_W; x++) {
      int32_t wx = startX + x;
      int32_t wy = startY + y;

      char tile = getTile(wx, wy);

      if (zombieAt(wx, wy)) tile = 'Z';

      d.setTextColor(tileColor(tile));
      d.drawString(String(tile),
                   x * TILE_W,
                   17 + y * TILE_H);
    }
  }

  // Player in screen center
  d.setTextColor(TFT_YELLOW);
  d.drawString("@",
               (VIEW_W / 2) * TILE_W,
               17 + (VIEW_H / 2) * TILE_H);

  d.setTextColor(TFT_WHITE);
  d.drawString("X:" + String(player.x) +
               " Y:" + String(player.y), 2, 111);

  d.drawString("? SETTINGS  I BAG  E USE", 2, 123);
}

void drawSettings() {
  auto &d = M5Cardputer.Display;

  d.fillScreen(TFT_BLACK);
  d.setTextColor(TFT_CYAN);
  d.drawString("GAME SETTINGS", 5, 5);

  d.setTextColor(TFT_WHITE);

  String names[4] = {
    "MOVE UP",
    "MOVE DOWN",
    "MOVE LEFT",
    "MOVE RIGHT"
  };

  char values[4] = {
    keyUp, keyDown, keyLeft, keyRight
  };

  for (int i = 0; i < 4; i++) {
    if (i == selectedSetting) {
      d.setTextColor(TFT_YELLOW);
    } else {
      d.setTextColor(TFT_WHITE);
    }

    d.drawString(
      String(i == selectedSetting ? "> " : "  ") +
      names[i] + " : " + String(values[i]),
      8, 30 + i * 17
    );
  }

  d.setTextColor(TFT_GREEN);
  d.drawString("W/S SELECT  ENTER CHANGE", 5, 103);
  d.drawString("? BACK", 5, 119);

  if (assigningKey) {
    d.fillRect(0, 55, 240, 25, TFT_BLACK);
    d.setTextColor(TFT_YELLOW);
    d.drawString("PRESS NEW KEY...", 45, 62);
  }
}

void drawInventory() {
  auto &d = M5Cardputer.Display;

  d.fillScreen(TFT_BLACK);
  d.setTextColor(TFT_CYAN);
  d.drawString("INVENTORY", 5, 5);

  d.setTextColor(TFT_WHITE);
  d.drawString("No items yet.", 10, 35);
  d.drawString("Loot system coming soon.", 10, 55);
  d.drawString("Press I to return.", 10, 110);
}

void drawGameOver() {
  auto &d = M5Cardputer.Display;

  d.fillScreen(TFT_BLACK);
  d.setTextColor(TFT_RED);
  d.drawString("YOU DIED", 85, 40);

  d.setTextColor(TFT_WHITE);
  d.drawString("WORLD SEED:", 65, 65);
  d.drawString(String(worldSeed), 75, 80);
}

// -----------------------------------------------------
// Keyboard input
// -----------------------------------------------------

char firstCharacter(Keyboard_Class::KeysState &s) {
  if (s.word.empty()) return 0;
  return tolower((unsigned char)s.word[0]);
}

void changeBinding(char c) {
  c = tolower((unsigned char)c);

  if (c < 32 || c > 126) return;

  switch (selectedSetting) {
    case 0: keyUp = c; break;
    case 1: keyDown = c; break;
    case 2: keyLeft = c; break;
    case 3: keyRight = c; break;
  }

  saveSettings();
  assigningKey = false;
}

void handleSettings(Keyboard_Class::KeysState &s) {
  char c = firstCharacter(s);

  if (assigningKey) {
    if (c) changeBinding(c);
    return;
  }

  if (c == '?') {
    settingsOpen = false;
    drawGame();
    return;
  }

  if (c == 'w') {
    selectedSetting--;
    if (selectedSetting < 0) selectedSetting = 3;
  }

  if (c == 's') {
    selectedSetting++;
    if (selectedSetting > 3) selectedSetting = 0;
  }

  if (s.enter) {
    assigningKey = true;
  }

  drawSettings();
}

void handleGameInput(Keyboard_Class::KeysState &s) {
  char c = firstCharacter(s);

  if (c == '?') {
    settingsOpen = true;
    drawSettings();
    return;
  }

  if (c == 'i') {
    inventoryOpen = !inventoryOpen;
    if (inventoryOpen) drawInventory();
    else drawGame();
    return;
  }

  if (inventoryOpen) return;

  if (c == keyUp) movePlayer(0, -1);
  else if (c == keyDown) movePlayer(0, 1);
  else if (c == keyLeft) movePlayer(-1, 0);
  else if (c == keyRight) movePlayer(1, 0);

  else if (c == 'e') {
    char t = getTile(player.x, player.y);

    if (t == 'S') {
      player.hunger += 10;
      player.thirst += 5;

      if (player.hunger > 100) player.hunger = 100;
      if (player.thirst > 100) player.thirst = 100;

      nextTurn();
    }
  }

  if (player.hp <= 0) drawGameOver();
  else drawGame();
}

// -----------------------------------------------------
// Setup and main loop
// -----------------------------------------------------

void setup() {
  auto cfg = M5.config();

  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1);

  loadSettings();

  spawnZombies();
  drawGame();
}

void loop() {
  M5Cardputer.update();

  if (M5Cardputer.Keyboard.isChange() &&
      M5Cardputer.Keyboard.isPressed()) {

    auto keys = M5Cardputer.Keyboard.keysState();

    if (settingsOpen) {
      handleSettings(keys);
    } else {
      handleGameInput(keys);
    }
  }

  delay(5);
}


