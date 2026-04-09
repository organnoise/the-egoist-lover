#ifndef ANIMATIONS_H
#define ANIMATIONS_H

#include <ArduinoJson.h>
#include <Preferences.h>

// ============================================================
// animations.h — JSON-driven keyframe animation loader
// ============================================================
//
// Animations live in /animations.json on LittleFS.
// Edit and upload that file from the browser (/animations page)
// without recompiling.
//
// JSON format:
//
//   {
//     "idle_animation": "home",
//     "animations": [
//       {
//         "name": "nod",
//         "zones": ["near", "far"],
//         "keyframes": [
//           [90,   0, 200],
//           [60, 150, 300],
//           [90, 150, 400]
//         ]
//       }
//     ]
//   }
//
// QUICK SETUP — call in setup() after randomSeed() and initFileSystem():
//
//   buildDecks();
//
// PICK NEXT ANIMATION FOR A ZONE — call in STATE_ZONE_CHECK:
//
//   Animation* anim = nextAnimationForZone(zone);  // 0=CLOSE 1=NEAR 2=FAR
//
// ============================================================


// ============================================================
// CONFIGURATION
// ============================================================

const int HOME_POSITION = 45;       // servo resting position (degrees)
#define   ANIM_NVS_NS  "hat"         // Preferences namespace
#define   ANIM_NVS_KEY "animations"  // key for the JSON string


// ============================================================
// ZONE BITMASK FLAGS
// ============================================================

#define ZONE_CLOSE  (1 << 0)
#define ZONE_NEAR   (1 << 1)
#define ZONE_FAR    (1 << 2)
#define ZONE_ALL    (ZONE_CLOSE | ZONE_NEAR | ZONE_FAR)


// ============================================================
// STRUCTS
// ============================================================

struct Keyframe {
  int position;   // servo degrees 0–180
  int travel;     // ms to move from previous position (0 = instant snap)
  int duration;   // ms to hold once arrived
};

struct Animation {
  char      name[32];
  Keyframe* keyframes;
  int       keyframeCount;
  int       zones;
};


// ============================================================
// DYNAMIC STORAGE
// ============================================================

static Animation* allAnimations   = nullptr;
static int        animationCount  = 0;
Animation*        animHome        = nullptr;

// Frees all previously loaded animation data.
static void _freeAnimations() {
  if (allAnimations) {
    for (int i = 0; i < animationCount; i++) {
      delete[] allAnimations[i].keyframes;
    }
    delete[] allAnimations;
    allAnimations  = nullptr;
    animationCount = 0;
    animHome       = nullptr;
  }
}

// Parse a zone name string to its bitmask value.
static int _zoneBit(const char* name) {
  if (strcasecmp(name, "close") == 0) return ZONE_CLOSE;
  if (strcasecmp(name, "near")  == 0) return ZONE_NEAR;
  if (strcasecmp(name, "far")   == 0) return ZONE_FAR;
  if (strcasecmp(name, "all")   == 0) return ZONE_ALL;
  return 0;
}


// ============================================================
// STORAGE INIT
// ============================================================

// Nothing to mount — Preferences uses NVS which is always available.
// Kept so main.ino call site doesn't need to change.
bool initFileSystem() {
  Serial.println("[FS] Using NVS (Preferences) for animation storage");
  return true;
}


// ============================================================
// FALLBACK ANIMATION
// ============================================================
// Loaded when the JSON file is missing or unreadable, so the
// installation can still run in a degraded state.

static Keyframe _fallbackKf[] = { { HOME_POSITION, 500, 0 } };
static Animation _fallbackAnim;

static void _installFallback() {
  _freeAnimations();
  _fallbackAnim.keyframes     = _fallbackKf;
  _fallbackAnim.keyframeCount = 1;
  _fallbackAnim.zones         = ZONE_ALL;
  strncpy(_fallbackAnim.name, "home", sizeof(_fallbackAnim.name));
  allAnimations  = &_fallbackAnim;
  animationCount = 1;
  animHome       = &_fallbackAnim;
  Serial.println("[ANIM] Using fallback home animation");
}


// ============================================================
// JSON LOADER
// ============================================================

// Load and parse animations JSON from NVS (Preferences).
// Rebuilds the allAnimations[] array in RAM.
// Returns true on success.
bool loadAnimations() {
  Preferences prefs;
  prefs.begin(ANIM_NVS_NS, true);  // read-only
  bool hasKey = prefs.isKey(ANIM_NVS_KEY);
  String jsonStr = hasKey ? prefs.getString(ANIM_NVS_KEY, "") : "";
  prefs.end();

  if (!hasKey || jsonStr.length() == 0) {
    Serial.println("[ANIM] No animations in NVS — using fallback");
    _installFallback();
    return false;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, jsonStr);

  if (err) {
    Serial.print("[ANIM] JSON parse error: ");
    Serial.println(err.c_str());
    _installFallback();
    return false;
  }

  JsonArray arr = doc["animations"].as<JsonArray>();
  if (arr.isNull() || arr.size() == 0) {
    Serial.println("[ANIM] No animations array in JSON — using fallback");
    _installFallback();
    return false;
  }

  _freeAnimations();

  int count = arr.size();
  allAnimations  = new Animation[count];
  animationCount = 0;

  for (JsonObject obj : arr) {
    Animation& anim = allAnimations[animationCount];

    // Name
    const char* nm = obj["name"] | "unnamed";
    strncpy(anim.name, nm, sizeof(anim.name) - 1);
    anim.name[sizeof(anim.name) - 1] = '\0';

    // Zones
    anim.zones = 0;
    JsonArray zones = obj["zones"].as<JsonArray>();
    if (zones.isNull()) {
      anim.zones = ZONE_ALL;  // no zones key at all — default to all zones
    } else {
      for (const char* z : zones) anim.zones |= _zoneBit(z);
      // explicit empty array [] means no zone assignment (e.g. home-only animation)
    }

    // Keyframes
    JsonArray kfs = obj["keyframes"].as<JsonArray>();
    int kfCount = kfs.isNull() ? 0 : kfs.size();
    anim.keyframes     = new Keyframe[max(kfCount, 1)];
    anim.keyframeCount = 0;

    for (JsonArray row : kfs) {
      if (row.size() < 3) continue;
      Keyframe& kf = anim.keyframes[anim.keyframeCount++];
      kf.position = row[0];
      kf.travel   = row[1];
      kf.duration = row[2];
    }

    if (anim.keyframeCount == 0) {
      // Degenerate animation — skip it
      delete[] anim.keyframes;
      anim.keyframes = nullptr;
      continue;
    }

    animationCount++;
  }

  // Resolve home pointer — support both new "idle_animation" key and old "home" key
  const char* homeName = doc["idle_animation"] | doc["home"] | "home";
  for (int i = 0; i < animationCount; i++) {
    if (strcmp(allAnimations[i].name, homeName) == 0) {
      animHome = &allAnimations[i];
      break;
    }
  }
  if (animHome == nullptr && animationCount > 0) {
    animHome = &allAnimations[0];  // fall back to first animation
  }

  Serial.print("[ANIM] Loaded ");
  Serial.print(animationCount);
  Serial.println(" animations from JSON");
  return true;
}


// ============================================================
// SHUFFLED DECKS
// ============================================================

struct AnimDeck {
  int* indices;
  int  count;
  int  cursor;
};

static AnimDeck decks[3];  // 0=CLOSE 1=NEAR 2=FAR

static void _shuffleDeck(AnimDeck& deck) {
  for (int i = deck.count - 1; i > 0; i--) {
    int j           = random(i + 1);
    int tmp         = deck.indices[i];
    deck.indices[i] = deck.indices[j];
    deck.indices[j] = tmp;
  }
  deck.cursor = 0;
}

static void _freeDeckIndices() {
  for (int z = 0; z < 3; z++) {
    delete[] decks[z].indices;
    decks[z].indices = nullptr;
    decks[z].count   = 0;
    decks[z].cursor  = 0;
  }
}

// Build all three zone decks from the loaded allAnimations[].
// Call after loadAnimations() in setup(), and again after a reload.
void buildDecks() {
  _freeDeckIndices();
  int zoneBits[3] = { ZONE_CLOSE, ZONE_NEAR, ZONE_FAR };

  for (int z = 0; z < 3; z++) {
    int cnt = 0;
    for (int i = 0; i < animationCount; i++) {
      if (allAnimations[i].zones & zoneBits[z]) cnt++;
    }
    decks[z].count   = cnt;
    decks[z].cursor  = cnt;   // start exhausted so first call shuffles
    decks[z].indices = cnt > 0 ? new int[cnt] : nullptr;

    int pos = 0;
    for (int i = 0; i < animationCount; i++) {
      if (allAnimations[i].zones & zoneBits[z]) decks[z].indices[pos++] = i;
    }
  }
}

// Returns the next animation for the given zone (0=CLOSE 1=NEAR 2=FAR).
// Reshuffles automatically when the deck is exhausted.
// Returns nullptr if no animations are assigned to that zone.
Animation* nextAnimationForZone(int zone) {
  if (zone < 0 || zone > 2) return nullptr;
  AnimDeck& deck = decks[zone];
  if (deck.count == 0 || deck.indices == nullptr) return nullptr;
  if (deck.cursor >= deck.count) _shuffleDeck(deck);
  return &allAnimations[deck.indices[deck.cursor++]];
}


#endif
