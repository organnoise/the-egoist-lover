#ifndef ANIMATIONS_H
#define ANIMATIONS_H

// ============================================================
// animations.h — Keyframe animation definitions and zone decks
// ============================================================
//
// QUICK SETUP — call in setup() after randomSeed():
//
//   buildDecks();
//
// PICK NEXT ANIMATION FOR A ZONE — call in STATE_ZONE_CHECK:
//
//   Animation* anim = nextAnimationForZone(zone);  // zone: 0=CLOSE 1=NEAR 2=FAR
//
// Each zone has its own shuffled deck. The deck reshuffles automatically
// when exhausted — no animation repeats until the full set has played.
//
// TO ADD ANIMATIONS:
//   1. Define a static Keyframe array (kf_yourname[]) — { position, travel, duration }
//        position = servo degrees 0–180
//        travel   = ms to move from previous position to this one (0 = instant snap)
//        duration = ms to hold once arrived
//   2. Add a row to allAnimations[] with name, keyframes, count, zone bitmask
// ============================================================


// ============================================================
// CONFIGURATION
// ============================================================

const int HOME_POSITION = 45;  // degrees — servo resting position


// ============================================================
// ZONE BITMASK FLAGS
// ============================================================

#define ZONE_CLOSE  (1 << 0)   // 0–80cm
#define ZONE_NEAR   (1 << 1)   // 80–125cm
#define ZONE_FAR    (1 << 2)   // 125–200cm
#define ZONE_ALL    (ZONE_CLOSE | ZONE_NEAR | ZONE_FAR)


// ============================================================
// STRUCTS
// ============================================================

struct Keyframe {
  int position;   // servo degrees 0–180
  int travel;     // ms to move from previous position to this one (0 = instant snap)
  int duration;   // ms to hold once arrived
};

struct Animation {
  const char* name;
  Keyframe*   keyframes;
  int         keyframeCount;
  int         zones;    // bitmask — which zones this animation can play in
};

#define ARRAY_SIZE(arr) (int)(sizeof(arr) / sizeof((arr)[0]))


// ============================================================
// ANIMATION DEFINITIONS
// ============================================================
// Servo range: 0–180 degrees. 90 = centre.
// These are placeholders — tune positions once the servo is mounted.
// Columns: { position, travel, duration }

static Keyframe kf_nod[] = {
//  pos  travel  hold
  {  90,    0,   200 },
  {  60,  150,   300 },
  {  90,  150,   200 },
  {  60,  150,   300 },
  {  90,  150,   400 },
};

static Keyframe kf_shy[] = {
//  pos  travel  hold
  {  90,    0,   300 },
  {  20,  800,   600 },
  {  90,  600,   800 },
};

static Keyframe kf_lean_in[] = {
//  pos  travel  hold
  {  90,    0,   200 },
  { 160,  500,   500 },
  {  90,  400,   400 },
};

static Keyframe kf_curious[] = {
//  pos  travel  hold
  {  90,    0,   100 },
  { 130,  300,   400 },
  {  90,  200,   200 },
  { 130,  250,   400 },
  {  90,  300,   500 },
};

static Keyframe kf_startled[] = {
//  pos  travel  hold
  {  90,    0,   100 },
  {   0,  100,   150 },
  {  90,  500,   600 },
};

static Keyframe kf_long_look[] = {
//  pos  travel  hold
  {  90,    0,   100 },
  {   0,  2000,   150 },
  {  90,  3000,   1000 },
};

static Keyframe kf_home[] = {
//  pos           travel  hold
  { HOME_POSITION, 2000,    0 },
};

static Animation allAnimations[] = {
  //  name          keyframes         count                         zones
  { "nod",       kf_nod,       ARRAY_SIZE(kf_nod),       ZONE_NEAR | ZONE_FAR      },
  { "shy",       kf_shy,       ARRAY_SIZE(kf_shy),       ZONE_ALL                  },
  { "lean_in",   kf_lean_in,   ARRAY_SIZE(kf_lean_in),   ZONE_CLOSE                },
  { "curious",   kf_curious,   ARRAY_SIZE(kf_curious),   ZONE_NEAR | ZONE_FAR      },
  { "startled",  kf_startled,  ARRAY_SIZE(kf_startled),  ZONE_CLOSE | ZONE_NEAR    },
  { "long look", kf_long_look, ARRAY_SIZE(kf_long_look), ZONE_NEAR                 },
  { "home",      kf_home,      ARRAY_SIZE(kf_home),      ZONE_FAR                  },
};

const int ANIMATION_COUNT = ARRAY_SIZE(allAnimations);


// ============================================================
// SHUFFLED DECKS
// ============================================================
// One deck per zone. Each deck is a Fisher-Yates shuffled index array
// into allAnimations[]. Refills and reshuffles when exhausted.

struct AnimDeck {
  int* indices;
  int  count;
  int  cursor;
};

static AnimDeck   decks[3];       // 0 = CLOSE, 1 = NEAR, 2 = FAR
Animation*        animHome = nullptr;  // direct pointer to the home animation

static void shuffleDeck(AnimDeck& deck) {
  for (int i = deck.count - 1; i > 0; i--) {
    int j           = random(i + 1);
    int tmp         = deck.indices[i];
    deck.indices[i] = deck.indices[j];
    deck.indices[j] = tmp;
  }
  deck.cursor = 0;
}

// Build all three zone decks. Call once in setup() after randomSeed().
void buildDecks() {
  int zoneBits[3] = { ZONE_CLOSE, ZONE_NEAR, ZONE_FAR };

  for (int z = 0; z < 3; z++) {
    int count = 0;
    for (int i = 0; i < ANIMATION_COUNT; i++) {
      if (allAnimations[i].zones & zoneBits[z]) count++;
    }

    decks[z].count   = count;
    decks[z].cursor  = count;  // start exhausted so first call triggers a shuffle
    decks[z].indices = new int[count];

    int pos = 0;
    for (int i = 0; i < ANIMATION_COUNT; i++) {
      if (allAnimations[i].zones & zoneBits[z]) {
        decks[z].indices[pos++] = i;
      }
    }
  }

  for (int i = 0; i < ANIMATION_COUNT; i++) {
    if (strcmp(allAnimations[i].name, "home") == 0) {
      animHome = &allAnimations[i];
      break;
    }
  }
}

// Returns a pointer to the next animation for the given zone.
// Reshuffles the deck automatically when exhausted.
// Returns nullptr if no animations are defined for the zone.
Animation* nextAnimationForZone(int zone) {
  if (zone < 0 || zone > 2) return nullptr;

  AnimDeck& deck = decks[zone];
  if (deck.count == 0) return nullptr;

  if (deck.cursor >= deck.count) {
    shuffleDeck(deck);
  }

  return &allAnimations[deck.indices[deck.cursor++]];
}

#endif
