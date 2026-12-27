// Classic Mode co-op: the rules, free of runtime dependencies so they can be tested on a plain byte buffer.
//
// The buffers are the game's gmGlobalModeMelee and gmGlobalCorps as they lie in guest memory (big-endian; only
// single bytes and one halfword are touched). Offsets were read from RSBE01 rev 1 and doldecomp/brawl.
//
// Fighter slots are numbered from 0 here: slot 0 is player 1, slot 1 the partner, slots 2..4 the enemies. On the
// final boss the hands keep slots 1 and 2 and the partner takes slot 3.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <istream>
#include <string>
#include <vector>

namespace ClassicCoop {

// Raise whenever a change to the co-op rules or to classic_coop.cpp makes the game behave differently: online, a device
// with another number is refused at the join (Gecko::BuildIdentity).
constexpr int kRulesVersion = 8;  // 8: Stage 11 with a CPU ally: all enemies on one team, no friendly fire; 7: Stage 11 keeps all three enemies, shared stocks only with two humans; 6: Stage 11 only: friendly fire between humans, enemy CPUs on two teams against a CPU ally; 5: lives by entry index, Start share, SD tag; 4: shared stocks that work, Start shares one, safety stock, partner name tag; 3: shared stocks

// gmGlobalModeMelee
constexpr uint32_t kGameModeByte = 0x08;     // bits 0xFC: the game mode
constexpr uint32_t kPlayerCountByte = 0x09;  // bits 0x1C: number of players
constexpr uint32_t kRuleByte = 0x0A;         // bit 0x01: Team Attack
constexpr uint32_t kIsTeams = 0x13;
constexpr uint32_t kCorpsKind = 0x14;        // 4: a team stage's stream of enemies
constexpr uint32_t kStageKind = 0x1A;        // u16
constexpr uint32_t kSlotBase = 0x98;
constexpr uint32_t kSlotSize = 0x5C;
constexpr int kSlotCount = 7;
constexpr uint32_t kModeBytes = kSlotBase + kSlotCount * kSlotSize;

// gmGlobalCorps: a team stage's enemies. They arrive in waves, a few on screen at a time.
constexpr uint32_t kCorpsFirstSlot = 0x00;   // the game sets 1; the enemies take the slots from here on
constexpr uint32_t kCorpsAtOnce = 0x02;
constexpr uint32_t kCorpsTotal = 0x03;
constexpr uint32_t kCorpsMembers = 0x01;     // how many the list below holds
constexpr uint32_t kCorpsCharacter = 0x24;   // of the first member; a Classic team is all one fighter
constexpr uint32_t kCorpsMember = 0x14;      // one list entry: +0 fighter, +1 costume color
constexpr uint32_t kCorpsColor = 0x01;       // within an entry
constexpr int kCorpsMaxMembers = 30;         // Classic lists 10
constexpr uint32_t kCorpsBytes = kCorpsCharacter + kCorpsMaxMembers * kCorpsMember;

// The match-end results (sora_melee 0x80955808), one record per player number; the game reads player 1's lives for
// the next stage from there.
constexpr uint32_t kResultFirst = 0x24;
constexpr uint32_t kResultBytes = 0x2AC;
constexpr uint32_t kResultState = 0x01;      // 3: no fighter
constexpr uint32_t kResultStocks = 0x0A;     // lives left
constexpr int kResultPlayers = 4;

// gmPlayerInitData
constexpr uint32_t kCharacter = 0x00;
constexpr uint32_t kState = 0x01;
constexpr uint32_t kPlayerId = 0x02;
constexpr uint32_t kPlayerNumber = 0x03;
constexpr uint32_t kStock = 0x04;
constexpr uint32_t kColorFile = 0x05;
constexpr uint32_t kColor = 0x06;
constexpr uint32_t kController = 0x07;
constexpr uint32_t kStartPoint = 0x08;
constexpr uint32_t kTeam = 0x0B;
constexpr uint32_t kNameTag = 0x18;
constexpr uint32_t kNameTagText = 0x0C;      // the tag's text, 12 bytes (6 UTF-16 characters), copied from the tag's record
constexpr uint32_t kProfile = 0x3D;          // the player's menu profile + 1
constexpr uint32_t kProfileFlags = 0x3E;     // bit 0x40: the profile's name tag is in use
constexpr uint32_t kFlags1C = 0x1C;          // bit 0x20: the game sets it on a team stage's CPU allies
constexpr uint32_t kCpuRank = 0x1F;
constexpr uint32_t kSlotIndex = 0x3F;

constexpr uint8_t kStateHuman = 0;
constexpr uint8_t kStateCpu = 1;
constexpr uint8_t kStateNone = 3;

constexpr uint8_t kPlayerTeam = 0;
constexpr uint8_t kEnemyTeam = 1;
constexpr uint16_t kBreakTheTargetsStage = 0x38;
constexpr uint8_t kCorpsStream = 4;
constexpr int kMaxFighters = 5;              // P1, the partner and three enemies
constexpr int kMaxEnemies = kMaxFighters - 2;
// The game loads the code of at most four fighter families at once: ftSlotManager has four module entries (0x8082C3C8)
// and every memory layout has at most the four heaps OverlayFighter1..4 to load them into. A fifth family would need
// both widened, so when player 1, the partner and the three enemies would make five (e.g. Mario, Luigi, Zelda,
// Ganondorf, Lucario on Stage 11) Join changes the third enemy to player 1's or the partner's fighter.
constexpr int kMaxFighterModules = 4;        // the game loads the code of at most four fighter families
constexpr int kMario = 0x00;
constexpr int kKirby = 0x06;
constexpr int kLuigi = 0x09;
constexpr uint8_t kMasterHand = 0x3C;
constexpr int kPartnerSlot = 1;
constexpr int kBossPartnerSlot = 3;          // slots 1 and 2 hold the hands, which are not loaded as fighters
constexpr int kFifthSlot = 4;

// HUD damage panel colors: 0..3 are the human players' red, blue, yellow and green; 4 is the CPU gray.
constexpr int kHudBlue = 1;
constexpr int kHudGray = 4;

struct Config {
    bool enabled = true;
    bool human = false;
    int fighter = kLuigi;  // gmCharacterKind
    int cpuLevel = 9;      // 1..9
    int port = 2;          // 1..4, for a human partner
    int hudColor = kHudBlue;  // the partner's damage panel
    int color = -1;        // costume chosen on the character select screen, or -1: the first free one
    int nameTag = -1;      // a human partner's name tag from that screen, or -1: the game's default
    int profile = 0;       // the human partner's menu profile + 1 from that screen, or 0
    int profileFlags = 0;  // the byte next to it
    int stocks = 0;        // lives carried over from the last stage, or 0: as many as player 1
};

// The game's CPU level table (main.dol 0x8042B858): level 1..9 -> cpuRank 0..100.
inline uint8_t CpuRankForLevel(int level) {
    static constexpr std::array<uint8_t, 9> kRanks = {0, 15, 21, 31, 42, 48, 60, 75, 100};
    return kRanks[static_cast<size_t>(level < 1 ? 0 : level > 9 ? 8 : level - 1)];
}

struct FighterName {
    const char* name;
    int kind;
};

// Fighters a player can pick. Bosses, Alloys, Giga Bowser and Wario-Man are left out.
constexpr FighterName kFighters[] = {
    {"mario", 0x00},       {"donkeykong", 0x01},  {"dk", 0x01},          {"link", 0x02},
    {"samus", 0x03},       {"zerosuitsamus", 0x04}, {"zss", 0x04},       {"yoshi", 0x05},
    {"kirby", 0x06},       {"fox", 0x07},         {"pikachu", 0x08},     {"luigi", 0x09},
    {"captainfalcon", 0x0A}, {"falcon", 0x0A},    {"ness", 0x0B},        {"bowser", 0x0C},
    {"peach", 0x0D},       {"zelda", 0x0E},       {"sheik", 0x0F},       {"iceclimbers", 0x10},
    {"marth", 0x13},       {"mrgameandwatch", 0x14}, {"gameandwatch", 0x14}, {"falco", 0x15},
    {"ganondorf", 0x16},   {"wario", 0x17},       {"metaknight", 0x18},  {"pit", 0x19},
    {"olimar", 0x1A},      {"lucas", 0x1B},       {"diddykong", 0x1C},   {"diddy", 0x1C},
    {"charizard", 0x1E},   {"squirtle", 0x20},    {"ivysaur", 0x22},     {"kingdedede", 0x23},
    {"dedede", 0x23},      {"lucario", 0x24},     {"ike", 0x25},         {"rob", 0x26},
    {"jigglypuff", 0x27},  {"toonlink", 0x28},    {"wolf", 0x29},        {"snake", 0x2A},
    {"sonic", 0x2B},
};

// Lower case, without spaces or punctuation: "Mr. Game & Watch" -> "mrgamewatch".
inline std::string Normalize(const std::string& text) {
    std::string out;
    for (const char c : text) {
        if (c >= 'A' && c <= 'Z') out += static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
    }
    return out;
}

// A whole decimal or 0x-prefixed number, or -1.
inline int ParseNumber(const std::string& text) {
    size_t i = 0;
    int base = 10;
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        i = 2;
    }
    if (i >= text.size()) return -1;
    int value = 0;
    for (; i < text.size(); ++i) {
        const char c = text[i];
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else if (base == 16 && c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        if (digit < 0 || value > 0xFFFF) return -1;
        value = value * base + digit;
    }
    return value;
}

// A fighter name or numeric gmCharacterKind of a playable fighter, or -1.
inline int ResolveFighter(const std::string& text) {
    const int number = ParseNumber(text);
    std::string name = Normalize(text);
    if (name == "mrgamewatch") name = "mrgameandwatch";
    for (const FighterName& f : kFighters) {
        if (number >= 0 ? f.kind == number : name == f.name) return f.kind;
    }
    return -1;
}

inline std::string Trim(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// "key = value" lines; '#' and ';' start comments; [sections] are ignored. A bad value keeps the default and
// is reported in `warnings`.
inline Config ParseConfig(std::istream& input, std::vector<std::string>& warnings) {
    Config config;
    std::string line;
    bool first = true;
    while (std::getline(input, line)) {
        if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);  // Notepad's UTF-8 mark
        first = false;
        line = Trim(line.substr(0, line.find_first_of("#;")));
        if (line.empty() || line[0] == '[') continue;
        const size_t equals = line.find('=');
        if (equals == std::string::npos) {
            warnings.push_back("ignored line without '=': " + line);
            continue;
        }
        const std::string key = Normalize(line.substr(0, equals));
        const std::string value = Trim(line.substr(equals + 1));
        const int number = ParseNumber(value);
        bool good = true;
        if (key == "enabled") {
            if (number == 0 || number == 1) config.enabled = number == 1;
            else good = false;
        } else if (key == "type") {
            const std::string type = Normalize(value);
            if (type == "cpu" || type == "human") config.human = type == "human";
            else good = false;
        } else if (key == "fighter") {
            const int kind = ResolveFighter(value);
            if (kind >= 0) config.fighter = kind;
            else good = false;
        } else if (key == "cpulevel") {
            if (number >= 1 && number <= 9) config.cpuLevel = number;
            else good = false;
        } else if (key == "port") {
            if (number >= 1 && number <= 4) config.port = number;
            else good = false;
        } else if (key == "hudcolor") {
            static constexpr const char* kColors[] = {"red", "blue", "yellow", "green"};
            const std::string color = Normalize(value);
            const auto found = std::find(std::begin(kColors), std::end(kColors), color);
            if (found != std::end(kColors)) config.hudColor = static_cast<int>(found - std::begin(kColors));
            else good = false;
        } else {
            warnings.push_back("unknown setting: " + line);
            continue;
        }
        if (!good) warnings.push_back("bad value, default kept: " + line);
    }
    return config;
}

inline uint8_t* Slot(uint8_t* mode, int index) { return mode + kSlotBase + static_cast<uint32_t>(index) * kSlotSize; }
inline const uint8_t* Slot(const uint8_t* mode, int index) {
    return mode + kSlotBase + static_cast<uint32_t>(index) * kSlotSize;
}

// gmSelCharData, the character select screen's memory (GameGlobal + 0x10)
constexpr uint32_t kSelMode = 0x04;          // which kind of screen
constexpr uint32_t kSelAreaKind = 0x0A;      // muSelchkind each panel starts on, 4 bytes per panel
constexpr uint32_t kSelPlayers = 0xB8;       // gmPlayerInitData per panel, kSlotSize apart
constexpr uint32_t kSelCharacter = 0x00;     // gmCharacterKind
constexpr uint32_t kSelState = 0x01;         // as kState
constexpr uint32_t kSelColor = 0x05;
constexpr uint32_t kSelController = 0x07;    // controller + 1, 0 for none
constexpr uint32_t kSelNameTag = 0x18;
constexpr uint32_t kSelLevel = 0x1F;         // CPU level - 1
constexpr uint32_t kSelBytes = 0x340;
constexpr uint8_t kSelClassic = 0x04;
constexpr uint8_t kSelTraining = 0x0A;       // the screen whose second panel is a CPU with a coin of its own
constexpr uint8_t kNoNameTag = 0x78;
constexpr uint8_t kNoSelectKind = 0x28;
constexpr int kPokemonTrainer = 0x1D;        // only the screen offers him; the ini names his Pokemon instead

// What was chosen for the second panel of the Classic Mode character select screen.
struct CssPick {
    bool valid = false;
    bool human = false;
    int fighter = kLuigi;
    int color = 0;
    int level = 9;       // 1..9
    int controller = 1;  // the human's, from 0
    int nameTag = kNoNameTag;
    int profile = 0;
    int profileFlags = 0;
};

inline bool Playable(int kind) {
    if (kind == kPokemonTrainer || kind == 0x1F || kind == 0x21) return true;   // the Trainer, whichever Pokemon leads
    for (const FighterName& f : kFighters) {
        if (f.kind == kind) return true;
    }
    return false;
}

// Reads the second panel after the screen has saved it. Invalid if the panel was empty.
inline CssPick ReadPick(const uint8_t* sel) {
    const uint8_t* record = sel + kSelPlayers + kSlotSize;
    CssPick pick;
    if (record[kSelState] != kStateHuman && record[kSelState] != kStateCpu) return pick;
    if (!Playable(record[kSelCharacter])) return pick;
    pick.human = record[kSelState] == kStateHuman;
    if (pick.human && record[kSelController] == 0) return pick;
    pick.fighter = record[kSelCharacter];
    pick.color = record[kSelColor];
    pick.level = record[kSelLevel] < 9 ? record[kSelLevel] + 1 : 9;
    pick.controller = pick.human ? record[kSelController] - 1 : 1;
    pick.nameTag = record[kSelNameTag];
    pick.profile = record[kProfile];
    pick.profileFlags = record[kProfileFlags];
    pick.valid = true;
    return pick;
}

// The settings for a stage: what was chosen on the screen, over the ini.
inline Config ApplyPick(Config config, const CssPick& pick) {
    if (!pick.valid) return config;
    config.human = pick.human;
    config.fighter = pick.fighter;
    config.color = pick.color;
    if (pick.human) {
        config.port = pick.controller + 1;
        config.nameTag = pick.nameTag;
        config.profile = pick.profile;
        config.profileFlags = pick.profileFlags;
    } else {
        config.cpuLevel = pick.level;
    }
    return config;
}

// What the second panel shows when the screen opens. `selectKind` is the muSelchkind of config.fighter. Player 1's
// costume is avoided if both start on the same fighter.
inline void PresetPanel(uint8_t* sel, const Config& config, uint8_t selectKind) {
    uint8_t* record = sel + kSelPlayers + kSlotSize;
    int color = config.color < 0 ? 0 : config.color;
    if (sel[kSelAreaKind] == selectKind && sel[kSelPlayers + kSelColor] == color) color = color == 0 ? 1 : 0;
    if (selectKind != kNoSelectKind) sel[kSelAreaKind + 4] = selectKind;
    record[kSelColor] = static_cast<uint8_t>(color);
    record[kSelLevel] = static_cast<uint8_t>(std::clamp(config.cpuLevel, 1, 9) - 1);
    record[kSelNameTag] = static_cast<uint8_t>(config.nameTag < 0 ? kNoNameTag : config.nameTag);
}

// The solo menu's line for Classic Mode ends "... It's that simple. (1 player)". The loaded copy is changed to a line
// of the same length, so the offsets of the message file stay as they are.
inline constexpr const char kSoloTextOld[] = "It's that simple. (1 player)";
inline constexpr const char kSoloTextNew[] = "That's simple. (1-2 players)";
static_assert(sizeof(kSoloTextOld) == sizeof(kSoloTextNew), "the new line must have the length of the old one");
inline constexpr const char kSoloTextBefore[] = "Defeat foes to advance! ";

// The text as the file keeps it: one byte a letter, or two (the high byte 0) for 16-bit text.
inline std::vector<uint8_t> SoloText(const char* text, bool wide) {
    std::vector<uint8_t> out;
    for (size_t i = 0; text[i] != 0; ++i) {
        if (wide) out.push_back(0);
        out.push_back(static_cast<uint8_t>(text[i]));
    }
    return out;
}

// Whether the text at `at` in `bytes` is the one in the solo menu: the sentence before it is the one for Classic Mode.
inline bool IsSoloMenuText(const uint8_t* bytes, size_t size, size_t at, bool wide) {
    const std::vector<uint8_t> before = SoloText(kSoloTextBefore, wide);
    if (at < before.size() || at > size) return false;
    return std::memcmp(bytes + at - before.size(), before.data(), before.size()) == 0;
}

// The second controller: port 2, or port 1 when player 1 holds port 2. `connected(port)` is asked from 0.
template <typename Connected>
int SecondController(int first, Connected&& connected) {
    const int port = first == 1 ? 0 : 1;
    return connected(port) ? port : -1;
}

// Slots 1..3 that fight against the player: every occupied one that is not a built-in ally.
inline std::vector<int> EnemySlots(const uint8_t* mode) {
    std::vector<int> enemies;
    const uint8_t playerTeam = Slot(mode, 0)[kTeam];
    for (int i = 1; i < 4; ++i) {
        const uint8_t* slot = Slot(mode, i);
        if (slot[kState] == kStateNone) continue;
        if (mode[kIsTeams] != 0 && slot[kTeam] == playerTeam) continue;
        enemies.push_back(i);
    }
    return enemies;
}

// Fighters that transform into one another share one code module and count once against kMaxFighterModules.
inline int Family(int kind) {
    if (kind == 0x04) return 0x03;                    // Zero Suit Samus -> Samus
    if (kind == 0x0F) return 0x0E;                    // Sheik -> Zelda
    if (kind == 0x11 || kind == 0x12) return 0x10;    // Popo, Nana -> Ice Climbers
    if (kind >= 0x1D && kind <= 0x22) return 0x1D;    // Pokemon Trainer and Pokemon
    return kind;
}

// Kirby and Pokemon Trainer carve extra memory areas out of their slot, which only slots 0..3 have names for.
inline bool NeedsSubHeaps(int kind) { return Family(kind) == kKirby || Family(kind) == 0x1D; }

enum class Verdict { Join, Disabled, NotAPlayerMatch, BreakTheTargets, TooManyFighters, NoEnemies, SlotTaken };

// What to do with the stage the game has just set up.
struct Plan {
    Verdict verdict = Verdict::Disabled;
    bool teamStage = false;
    int enemies = 0;       // on screen at once
    int fighter = kLuigi;  // the partner's: the configured one unless the stage cannot take it
    int fighters() const { return 2 + enemies; }
};

// How many fighter code modules these fighters need between them.
inline int FamilyCount(std::vector<int> kinds) {
    for (int& kind : kinds) kind = Family(kind);
    std::sort(kinds.begin(), kinds.end());
    return static_cast<int>(std::unique(kinds.begin(), kinds.end()) - kinds.begin());
}

// The fighter an enemy changes to when a stage would need a fifth module: player 1's or the partner's, avoiding Kirby
// and Pokemon Trainer (extra memory areas, more copy pools), and Kirby if it has to be one of those two.
inline int SharedFighter(int player, int partner) {
    if (!NeedsSubHeaps(player)) return player;
    if (!NeedsSubHeaps(partner)) return partner;
    return Family(player) == kKirby ? partner : player;
}

// `corps` is read on team stages only.
inline Plan MakePlan(const uint8_t* mode, const uint8_t* corps, const Config& config) {
    Plan plan;
    plan.fighter = config.fighter;
    if (!config.enabled) return plan;
    plan.verdict = Verdict::NotAPlayerMatch;
    if (Slot(mode, 0)[kState] != kStateHuman) return plan;
    plan.verdict = Verdict::BreakTheTargets;
    const uint16_t stage = static_cast<uint16_t>((mode[kStageKind] << 8) | mode[kStageKind + 1]);
    if (stage == kBreakTheTargetsStage) return plan;

    std::vector<int> enemyKinds;
    plan.teamStage = mode[kCorpsKind] == kCorpsStream;
    if (plan.teamStage) {
        if (corps != nullptr) plan.enemies = std::min(corps[kCorpsAtOnce], corps[kCorpsTotal]);
        if (plan.enemies > 0) enemyKinds.push_back(corps[kCorpsCharacter]);
    } else {
        for (const int i : EnemySlots(mode)) enemyKinds.push_back(Slot(mode, i)[kCharacter]);
        plan.enemies = static_cast<int>(enemyKinds.size());
    }
    plan.verdict = Verdict::NoEnemies;
    if (plan.enemies == 0) return plan;
    plan.verdict = Verdict::TooManyFighters;
    if (plan.enemies > kMaxEnemies) return plan;
    plan.verdict = Verdict::Join;
    plan.fighter = config.fighter;
    return plan;
}

// Where an enemy in `index` starts. Stages have four start points, so the fifth fighter shares one.
inline void PlaceEnemy(uint8_t* slot, int index) {
    slot[kPlayerId] = static_cast<uint8_t>(index);
    slot[kStartPoint] = static_cast<uint8_t>(std::min(index, 3));
    slot[kSlotIndex] = static_cast<uint8_t>(index);
}

inline void SetCoopRules(uint8_t* mode, int fighters, bool teamAttack = false) {
    mode[kIsTeams] = 1;
    mode[kRuleByte] = static_cast<uint8_t>(teamAttack ? (mode[kRuleByte] | 0x01) : (mode[kRuleByte] & ~0x01));
    mode[kPlayerCountByte] = static_cast<uint8_t>((mode[kPlayerCountByte] & ~0x1C) | ((fighters << 2) & 0x1C));
}

// Writes the partner into slot `index`, on player 1's team. The slot must hold the game's empty default.
inline void FillPartner(uint8_t* mode, int index, const Config& config, int fighter) {
    uint8_t* player = Slot(mode, 0);
    player[kTeam] = kPlayerTeam;

    uint8_t* partner = Slot(mode, index);
    partner[kCharacter] = static_cast<uint8_t>(fighter);
    partner[kState] = config.human ? kStateHuman : kStateCpu;
    partner[kPlayerId] = static_cast<uint8_t>(index);
    partner[kStock] = config.stocks > 0 ? static_cast<uint8_t>(config.stocks) : player[kStock];
    partner[kColorFile] = 0;
    partner[kColor] = 0;
    partner[kStartPoint] = 1;
    partner[kTeam] = kPlayerTeam;
    partner[kSlotIndex] = static_cast<uint8_t>(index);
    if (config.human) {
        // The game stores a controller as its port number + 1 (0 = none), here and in the select screen's records.
        int controller = config.port;
        if (controller == player[kController]) controller = player[kController] == 2 ? 1 : 2;
        partner[kController] = static_cast<uint8_t>(controller);
        if (config.nameTag >= 0) partner[kNameTag] = static_cast<uint8_t>(config.nameTag);
        if (config.profile > 0) {  // the game shows a tag only for a player with a profile (see ApplyPartnerTag)
            partner[kProfile] = static_cast<uint8_t>(config.profile);
            partner[kProfileFlags] = static_cast<uint8_t>(config.profileFlags);
        }
    } else {
        partner[kController] = 0;
        partner[kNameTag] = 0;
        partner[kFlags1C] |= 0x20;  // as the game's own CPU allies
        partner[kCpuRank] = CpuRankForLevel(config.cpuLevel);
    }
}

// The fighter a team stage's enemies play. The partner always keeps the chosen one, so this differs from the game's
// `team` in one case only: Team Kirby with player 1 and the partner both Kirby or Pokemon Trainer. All five would need
// extra memory areas and only four slots have names for them, so the team plays Mario.
inline int TeamFighter(int team, int player, int partner, int fighters) {
    const bool tooMany = fighters > kFifthSlot && NeedsSubHeaps(team) && NeedsSubHeaps(player) && NeedsSubHeaps(partner);
    return tooMany ? kMario : team;
}

// The player slot whose extra memory area names the fifth fighter borrows (or the boss partner, which needs none of
// them): the partner's, unless the partner uses them itself, then player 1's (TeamFighter sees to it that he does not).
inline int SubHeapLender(bool boss, int partnerFighter) {
    return !boss && NeedsSubHeaps(partnerFighter) ? 0 : kPartnerSlot;
}

// Puts the partner in slot 1 (replacing any built-in allies) and the enemies after it on one opposing team, and
// turns Teams on with Team Attack off. Call only when the plan says Join. `resetSlot(i)` must restore slot i to
// the game's empty default (fn_8004FF3C). The partner's color is left at 0 for the caller to pick.
// Returns the slot of the enemy that had to change fighter (its color is 0 too), or -1.
template <typename ResetSlot>
int Join(uint8_t* mode, uint8_t* corps, const Config& config, const Plan& plan, ResetSlot&& resetSlot) {
    // A team stage's enemy slots are still empty: keep them as the game set them up, one slot further on.
    std::vector<std::array<uint8_t, kSlotSize>> enemies;
    std::vector<int> from;
    bool finalStage = false;
    if (plan.teamStage) {
        const int team = corps[kCorpsCharacter];
        const int fighter = TeamFighter(team, Slot(mode, 0)[kCharacter], plan.fighter, plan.fighters());
        if (fighter != team) {
            const int members = std::min<int>(corps[kCorpsMembers], kCorpsMaxMembers);
            for (int i = 0; i < members; ++i) corps[kCorpsCharacter + i * kCorpsMember] = static_cast<uint8_t>(fighter);
        }
        for (int i = 1; i <= plan.enemies; ++i) from.push_back(i);
    } else {
        from = EnemySlots(mode);
        finalStage = static_cast<int>(from.size()) == kMaxEnemies;  // three opponents: Stage 11, before Master Hand
        // The fifth fighter (the last enemy here) should not need the extra memory areas.
        if (static_cast<int>(from.size()) == kMaxEnemies) {
            std::stable_partition(from.begin(), from.end(),
                                  [&](int i) { return NeedsSubHeaps(Slot(mode, i)[kCharacter]); });
        }
    }
    for (const int i : from) {
        std::array<uint8_t, kSlotSize> copy;
        std::memcpy(copy.data(), Slot(mode, i), kSlotSize);
        enemies.push_back(copy);
    }
    int changed = -1;  // index into enemies
    // Stage 11: the fifth fighter (the last enemy, in the extra heap) is never another copy of the very fighter that
    // player 1 or the partner plays (two Ikes hung the stage). It plays another fighter of the match instead, one
    // whose code is loaded already, so the three enemies all stay.
    bool swapped = false;
    if (!plan.teamStage && static_cast<int>(enemies.size()) == kMaxEnemies) {
        auto& last = enemies.back();
        const int kind = last[kCharacter];
        if (kind == Slot(mode, 0)[kCharacter] || kind == plan.fighter) {
            std::vector<int> candidates = {plan.fighter, Slot(mode, 0)[kCharacter]};
            for (size_t i = 0; i + 1 < enemies.size(); ++i) candidates.push_back(enemies[i][kCharacter]);
            for (const int candidate : candidates) {
                if (candidate != kind && candidate != Slot(mode, 0)[kCharacter] && candidate != plan.fighter && !NeedsSubHeaps(candidate)) {
                    last[kCharacter] = static_cast<uint8_t>(candidate);
                    last[kColor] = 0;
                    last[kColorFile] = 0;
                    swapped = true;
                    break;
                }
            }
        }
    }
    if (!plan.teamStage && static_cast<int>(enemies.size()) == kMaxEnemies) {
        const int player = Slot(mode, 0)[kCharacter];
        std::vector<int> kinds = {player, plan.fighter};
        for (const auto& enemy : enemies) kinds.push_back(enemy[kCharacter]);
        if (FamilyCount(kinds) > kMaxFighterModules) {
            auto& third = enemies.back();
            third[kCharacter] = static_cast<uint8_t>(SharedFighter(player, plan.fighter));
            third[kColor] = 0;
            third[kColorFile] = 0;
            changed = kMaxEnemies - 1;
            // It must not need extra areas in the fifth slot. Five families mean the other two enemies do not.
            if (NeedsSubHeaps(third[kCharacter])) {
                std::rotate(enemies.begin(), enemies.end() - 1, enemies.end());
                changed = 0;
            }
        }
    }
    if (swapped && changed < 0) changed = kMaxEnemies - 1;
    for (int i = 1; i < kMaxFighters; ++i) resetSlot(i);

    FillPartner(mode, kPartnerSlot, config, plan.fighter);

    int index = 2;
    for (const auto& copy : enemies) {
        uint8_t* slot = Slot(mode, index);
        std::memcpy(slot, copy.data(), kSlotSize);
        PlaceEnemy(slot, index);
        if (!plan.teamStage) {
            // Every non-team stage keeps the game's single enemy team (Stage 11 with a CPU ally included: nobody hits
            // a teammate). Stage 11 with two humans is free for all through Team Attack (SetCoopRules below).
            slot[kTeam] = kEnemyTeam;
            slot[kFlags1C] &= static_cast<uint8_t>(~0x20);
        }
        ++index;
    }
    if (plan.teamStage) corps[kCorpsFirstSlot] = 2;
    // Stage 11 with two humans: Team Attack on, so they hit each other and the enemies hit each other.
    SetCoopRules(mode, index, finalStage && config.human);
    return changed < 0 ? -1 : 2 + changed;
}

// Break the Targets with a second human. The stage has no enemies, so every slot after player 1 is empty; the partner
// takes the fourth one, as against the hands, because the bonus scene is set up for one fighter and the loader and
// heap machinery of the boss (Loaders::Targets, the extra heap) already knows how to bring a second one in. It starts
// where player 1 does (the stage only has to know one start point). A CPU partner sits this stage out as before.
inline Plan MakeTargetsPlan(const uint8_t* mode, const Config& config) {
    Plan plan;
    plan.fighter = config.fighter;
    if (!config.enabled) return plan;
    plan.verdict = Verdict::NotAPlayerMatch;
    if (Slot(mode, 0)[kState] != kStateHuman) return plan;
    plan.verdict = Verdict::BreakTheTargets;
    const uint16_t stage = static_cast<uint16_t>((mode[kStageKind] << 8) | mode[kStageKind + 1]);
    if (stage != kBreakTheTargetsStage || !config.human) return plan;
    plan.verdict = Verdict::SlotTaken;
    for (int i = 1; i < kSlotCount; ++i) {
        if (Slot(mode, i)[kState] != kStateNone) return plan;
    }
    plan.verdict = Verdict::Join;
    return plan;
}

// `resetSlot` as for Join. The partner is on player 1's team (friendly fire off), and both start at the same point.
template <typename ResetSlot>
void JoinTargets(uint8_t* mode, const Config& config, const Plan& plan, ResetSlot&& resetSlot) {
    const int count = std::max(1, (mode[kPlayerCountByte] >> 2) & 0x07);
    resetSlot(kBossPartnerSlot);
    FillPartner(mode, kBossPartnerSlot, config, plan.fighter);
    Slot(mode, kBossPartnerSlot)[kStartPoint] = 0;
    SetCoopRules(mode, count + 1);
}

// The final boss. The hands are not fighters to the game (their slots are marked empty, but the game reads the hands
// themselves from slots 2 and 3 for their health panels), so the partner takes the unused fourth slot and only the
// team rules change. The boss scene has fighter memory for two players, hence Loaders::Boss and the extra heap.
inline Plan MakeBossPlan(const uint8_t* mode, const Config& config) {
    Plan plan;
    plan.fighter = config.fighter;
    if (!config.enabled) return plan;
    plan.verdict = Verdict::NotAPlayerMatch;
    if (Slot(mode, 0)[kState] != kStateHuman) return plan;
    plan.verdict = Verdict::NoEnemies;
    if (Slot(mode, 1)[kCharacter] != kMasterHand || Slot(mode, kBossPartnerSlot)[kState] != kStateNone) return plan;
    plan.verdict = Verdict::Join;
    return plan;
}

// `resetSlot` as for Join. The player count the game wrote includes the hands, so the partner is one more.
template <typename ResetSlot>
void JoinBoss(uint8_t* mode, const Config& config, const Plan& plan, ResetSlot&& resetSlot) {
    const int count = (mode[kPlayerCountByte] >> 2) & 0x07;
    resetSlot(kBossPartnerSlot);
    FillPartner(mode, kBossPartnerSlot, config, plan.fighter);
    SetCoopRules(mode, count + 1);
}

// The partner's controls against the hands. The game's CPU only ever targets fighters, and the hands are stage
// enemies, so against them it stands still; this steers it instead. Simple on purpose: get below or beside the
// nearest hand, then attack on the ground or jump up to it.
struct Point {
    float x = 0;
    float y = 0;
};

struct PadState {
    bool drive = false;  // false: leave the game CPU's controls (off the stage it has to recover by itself)
    float x = 0;         // main stick, -1..1
    float y = 0;
    uint32_t buttons = 0;
};

constexpr uint32_t kPadAttack = 1u << 0;
constexpr uint32_t kPadSpecial = 1u << 1;
constexpr uint32_t kPadJump = 1u << 2;
constexpr uint32_t kPadShield = 1u << 3;  // (grab is attack and shield together)

// Grab escape. The statuses a fighter is in while held: the fighters' grab (pulled, held, pummelled) and the hands'.
constexpr uint32_t kStatusCapturePulled = 0x73;
constexpr uint32_t kStatusCaptureWait = 0x74;
constexpr uint32_t kStatusCaptureDamage = 0x75;
constexpr uint32_t kStatusCaptureHand = 0xFA;

inline bool IsGrabStatus(uint32_t status) {
    return status == kStatusCapturePulled || status == kStatusCaptureWait || status == kStatusCaptureDamage ||
           status == kStatusCaptureHand;
}

// Frames between two presses: 2 (30 presses a second) from level 8, 3 from level 5, 4 below.
inline uint32_t MashPeriod(int level) { return level >= 8 ? 2u : level >= 5 ? 3u : 4u; }

// The controls of the n-th frame (from 0) of being held: a press of attack and of special in turn, each with a flick
// of the stick, then neutral for the rest of the period, which is what makes the presses and flicks new each time. The
// flicks go right, left, up and down in turn. Below level 5 a press in four is left out.
inline PadState MashPad(uint32_t frame, int level) {
    const uint32_t period = MashPeriod(level);
    PadState pad;
    pad.drive = true;
    if (frame % period != 0) return pad;
    const uint32_t press = frame / period;
    if (level < 5 && (press * 2654435761u >> 28) % 4 == 3) return pad;
    pad.buttons = press % 2 == 0 ? kPadAttack : kPadSpecial;
    switch ((press / 2) % 4) {
        case 0: pad.x = 1.0f; break;
        case 1: pad.x = -1.0f; break;
        case 2: pad.y = 1.0f; break;
        default: pad.y = -1.0f; break;
    }
    return pad;
}
constexpr float kStageEdge = 85.0f;   // Final Destination's floor, roughly
constexpr float kStageFloor = -8.0f;  // below this the partner is off the stage
constexpr float kChaseLimit = 70.0f;  // never chase closer to an edge than this
constexpr float kReachX = 18.0f;
constexpr float kAirReachX = 28.0f;
constexpr float kHighTarget = 14.0f;  // higher than this needs a jump

// `frame` counts the frames of the fight; a lower CPU level waits longer between attacks.
inline PadState FightHand(Point self, Point hand, uint32_t frame, int level) {
    PadState pad;
    if (!(std::fabs(self.x) <= kStageEdge && self.y >= kStageFloor)) return pad;
    if (!(std::isfinite(hand.x) && std::isfinite(hand.y))) return pad;
    pad.drive = true;
    const float dx = std::clamp(hand.x, -kChaseLimit, kChaseLimit) - self.x;
    const float dy = hand.y - self.y;
    const float toward = dx >= 0 ? 1.0f : -1.0f;
    const uint32_t wait = static_cast<uint32_t>(9 - std::clamp(level, 1, 9)) * 6u;
    const bool high = dy > kHighTarget;

    if (std::fabs(dx) > (high ? kAirReachX : kReachX)) {
        pad.x = toward;  // run there
        return pad;
    }
    if (high) {  // jump, up attack, double jump, up attack, land
        const uint32_t t = frame % (60u + wait);
        if (t < 60u) pad.x = std::fabs(dx) > 4.0f ? toward * 0.6f : 0.0f;
        if (t < 6u || (t >= 24u && t < 30u)) pad.buttons = kPadJump;
        if ((t >= 12u && t < 15u) || (t >= 36u && t < 39u)) {
            pad.x = 0;
            pad.y = 1.0f;
            pad.buttons = kPadAttack;
        }
        return pad;
    }
    // On the ground: two tilts, then a smash (the stick snaps from the middle to full as A goes down).
    const uint32_t period = 28u + wait;
    const uint32_t t = frame % period;
    const bool smash = (frame / period) % 3u == 2u;
    if (t >= 4u && t < 7u) {
        pad.x = toward * (smash ? 1.0f : 0.5f);
        pad.buttons = kPadAttack;
    }
    return pad;
}

// ---- Olimar against the hands ----------------------------------------------------------------------------------

constexpr int kPikminWanted = 3;  // fewer than this and he plucks more

// The length of the game's soArrayList, from the word after its vtable pointer (soArrayList::size).
inline int SoListSize(uint32_t word) {
    const uint32_t turned = (word << 15) | (word >> 17);
    return static_cast<int32_t>(turned & 0xFC000000u) >> 27;
}

constexpr int kPluckBurst = 3;            // never more plucks in a row than this
constexpr uint32_t kPluckCycle = 30u;     // one pluck's animation, and a little
constexpr uint32_t kPluckRest = 600u;     // frames of fighting before the next burst

struct PluckState {
    bool plucking = false;
    uint32_t timer = 0;      // frames into the burst
    uint32_t restUntil = 0;  // the fight's frame from which he may pluck again
};

// Olimar's Pikmin moves, on top of FightHand: a short burst of Neutral B (pluck) when short of Pikmin, then at least
// kPluckRest frames of fighting, with now and then Side B (throw). `pikmin` is how many he has out, or -1 when that
// cannot be read. drive false: no special move this frame, FightHand's controls stand.
inline PadState OlimarSpecials(PluckState& state, Point self, Point hand, uint32_t frame, int pikmin, bool grounded) {
    PadState pad;
    if (!(std::fabs(self.x) <= kStageEdge && self.y >= kStageFloor)) return pad;
    if (!(std::isfinite(hand.x) && std::isfinite(hand.y))) return pad;
    if (!state.plucking && grounded && frame >= state.restUntil && pikmin < kPikminWanted) {
        state.plucking = true;
        state.timer = 0;
    }
    if (state.plucking) {
        const bool between = state.timer % kPluckCycle == 0;
        if ((between && state.timer > 0 && pikmin >= kPikminWanted) ||
            state.timer >= static_cast<uint32_t>(kPluckBurst) * kPluckCycle) {
            state.plucking = false;
            state.restUntil = frame + kPluckRest;
        } else if (grounded) {
            pad.drive = true;  // stand still, B once per cycle
            if (state.timer % kPluckCycle < 3u) pad.buttons = kPadSpecial;
            ++state.timer;
            return pad;
        }
    }
    if (pikmin == 0) return pad;
    const float dx = hand.x - self.x;
    const float dy = hand.y - self.y;
    const uint32_t t = frame % 100u;
    if (t < 4u && std::fabs(dx) < 55.0f && dy > -20.0f && dy < 45.0f) {
        pad.drive = true;  // the stick snaps to the side as B goes down
        pad.x = dx >= 0 ? 1.0f : -1.0f;
        if (t >= 1u) pad.buttons = kPadSpecial;
    }
    return pad;
}

// ---- Defence --------------------------------------------------------------------------------------------------

// The nearest danger to the partner this frame.
struct Threat {
    float frames = -1;    // until it connects; below 0: none
    bool hitbox = false;  // a shield stops it; false: a hand closing in, which may be about to grab
    float x = 0;          // where it is
};

constexpr float kBodyRadius = 6.0f;  // the partner, as a circle

// Frames until a circle of `reach` around `threat`, moving at `velocity` relative to `self`, touches the partner;
// -1 if it is not coming.
inline float FramesToContact(Point self, Point threat, Point velocity, float reach) {
    const float dx = self.x - threat.x;
    const float dy = self.y - threat.y;
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (!std::isfinite(distance)) return -1;
    const float gap = distance - reach - kBodyRadius;
    if (gap <= 0) return 0;
    const float closing = (velocity.x * dx + velocity.y * dy) / distance;
    return closing > 0.2f ? gap / closing : -1;
}

// How often (percent) a CPU of this level reacts to a danger at all.
inline int ReactionChance(int level) {
    constexpr int kChance[9] = {8, 12, 18, 25, 35, 48, 72, 85, 95};
    return kChance[std::clamp(level, 1, 9) - 1];
}

// How many frames ahead of the hit it presses. 7 and up wait for the Powershield window; lower levels press early and
// merely block.
inline float ReactionLead(int level) {
    if (level >= 9) return 2.0f;
    if (level >= 7) return 3.0f;
    return 8.0f;
}

enum class Defence { None, Shield, SpotDodge, Roll, AirDodge };

// What the partner is doing to defend itself, from frame to frame.
struct Defender {
    Defence action = Defence::None;
    int age = 0;
    int quiet = 0;       // frames of shielding with nothing close
    int cooldown = 0;
    bool passed = false;  // the current danger has had its answer; not asked again until it is gone
    float away = 1.0f;    // which way a roll goes
};

// One frame of defence against the hands. drive true: these are the partner's controls (Shield is a new press on the
// first frame). One danger is answered once: a hitbox that stays out does not keep the shield up. `random` is any
// well-mixed number.
inline PadState Defend(Defender& d, const Threat& threat, Point self, int level, bool grounded, uint32_t random) {
    PadState pad;
    const bool danger = threat.frames >= 0 && threat.frames <= ReactionLead(level);
    if (d.action == Defence::None) {
        if (d.cooldown > 0) {
            --d.cooldown;
            return pad;
        }
        if (!danger) {
            if (threat.frames < 0) d.passed = false;
            return pad;
        }
        if (d.passed) return pad;
        if (static_cast<int>(random % 100u) >= ReactionChance(level)) {
            d.passed = true;
            return pad;
        }
        if (!grounded) {
            d.action = Defence::AirDodge;
        } else if (threat.hitbox) {
            d.action = Defence::Shield;
        } else {
            d.action = (random >> 8) & 1u ? Defence::Roll : Defence::SpotDodge;
            d.away = self.x > 45.0f ? -1.0f : self.x < -45.0f ? 1.0f : threat.x >= self.x ? -1.0f : 1.0f;
        }
        d.age = 0;
        d.quiet = 0;
    }

    pad.drive = true;
    pad.buttons = kPadShield;
    bool done = false;
    int cooldown = 0;
    switch (d.action) {
    case Defence::Shield:
        d.quiet = threat.frames >= 0 && threat.frames <= 8.0f ? 0 : d.quiet + 1;
        done = d.age >= 30 || d.quiet >= 5 || !grounded;
        cooldown = 8;
        break;
    case Defence::SpotDodge:
        if (d.age >= 1) pad.y = -1.0f;  // shield first, then the stick flicks
        done = d.age >= 3;
        cooldown = 30;
        break;
    case Defence::Roll:
        if (d.age >= 1) pad.x = d.away;
        done = d.age >= 3;
        cooldown = 35;
        break;
    case Defence::AirDodge:
        done = d.age >= 1;
        cooldown = 45;
        break;
    case Defence::None: break;
    }
    ++d.age;
    if (done) {
        d.action = Defence::None;
        d.cooldown = cooldown;
        d.passed = true;
    }
    return pad;
}

// How long each move takes to put out its first hitbox, learned by watching: a key names the attacker and the move.
struct OnsetTable {
    static constexpr int kSize = 192;
    uint32_t keys[kSize] = {};
    uint8_t frames[kSize] = {};
    int next = 0;

    int Find(uint32_t key) const {
        for (int i = 0; i < kSize; ++i) {
            if (keys[i] == key) return frames[i];
        }
        return -1;
    }
    // Keeps the earliest seen. A key of 0 is an empty entry and is never learned.
    void Learn(uint32_t key, int after) {
        if (key == 0 || after < 1 || after > 90) return;
        for (int i = 0; i < kSize; ++i) {
            if (keys[i] != key) continue;
            if (after < frames[i]) frames[i] = static_cast<uint8_t>(after);
            return;
        }
        keys[next] = key;
        frames[next] = static_cast<uint8_t>(after);
        next = (next + 1) % kSize;
    }
};

// The match in the game's memory, as far as the later hooks need to recognise it.
struct Match {
    bool active = false;   // the partner is in it
    bool boss = false;
    bool targets = false;  // Break the Targets, with a second human
    bool human = false;    // the partner is a second human (shared stocks are for two humans only)
    bool teamStage = false;
    int fighters = 0;      // on screen at once
    int partnerSlot = kPartnerSlot;
    uint8_t fighter = 0;
    uint8_t gameMode = 0;
    uint16_t stageKind = 0;
};

inline uint16_t StageKindOf(const uint8_t* mode) {
    return static_cast<uint16_t>((mode[kStageKind] << 8) | mode[kStageKind + 1]);
}

// Whether `mode` still describes `match`, so that another mode played afterwards is left alone. The game writes the
// boss's stage kind after setting up its fighters, so there the hand in slot 1 identifies it instead.
inline bool IsMatch(const uint8_t* mode, const Match& match) {
    if (!match.active || (mode[kGameModeByte] >> 2) != match.gameMode) return false;
    const uint8_t* partner = Slot(mode, match.partnerSlot);
    if (partner[kState] == kStateNone || partner[kCharacter] != match.fighter) return false;
    return match.boss ? Slot(mode, 1)[kCharacter] == kMasterHand : StageKindOf(mode) == match.stageKind;
}

// The game chooses which player loaders to create before each match: players 1..4 for a Classic stage, and only
// players 1 and 2 for the final boss. `mask` has one bit per player; `added` remembers which bit is ours, to take it
// out again afterwards (the game carries the mask over from one scene to the next).
enum class Loaders { Vanilla, Boss, Five, Targets };

inline uint32_t LoaderMask(uint32_t mask, Loaders wanted, uint32_t& added) {
    constexpr uint32_t kFirstFour = 0x0Fu;
    constexpr uint32_t kBeyondFourth = 0x70u;
    constexpr uint32_t kBossMask = 0x03u;  // what the game asks for before the hands
    constexpr uint32_t kBossBit = 1u << kBossPartnerSlot;
    constexpr uint32_t kFifthBit = 1u << kFifthSlot;
    constexpr uint32_t kTargetsMark = 0x100u;  // in `added`: the fourth player's bit is ours, for Break the Targets
    if (wanted == Loaders::Targets) {
        // The scene asks for player 1 alone (nothing in bits 1..3): add the fourth player's loader.
        if ((mask & kFirstFour) == 0x01u) {
            added |= kTargetsMark;
            mask |= kBossBit;
        }
        return mask;
    }
    if ((added & kTargetsMark) != 0 && (mask & kFirstFour) == (0x01u | kBossBit)) mask &= ~kBossBit;
    if (wanted == Loaders::Boss) {
        if ((mask & kFirstFour) == kBossMask) {
            added |= kBossBit;
            mask |= kBossBit;
        }
        return mask;
    }
    // Take out our bits where only we can have left them.
    if ((added & kBossBit) != 0 && (mask & kFirstFour) == (kBossMask | kBossBit)) mask &= ~kBossBit;
    if (wanted == Loaders::Five) {
        added &= kFifthBit;
        if ((mask & (1u << 3)) != 0 && (mask & kFifthBit) == 0) {
            added = kFifthBit;
            mask |= kFifthBit;
        }
        return mask;
    }
    if ((added & kFifthBit) != 0 && (mask & kBeyondFourth) == kFifthBit) mask &= ~kFifthBit;
    added = 0;
    return mask;
}

// The damage panel color for player `index`, or -1 to leave the game's choice. With team colors on, both of the
// player's side would be red and the enemies' CPU panels blue: the partner gets its own color and the enemy CPUs the
// usual gray.
inline int HudColor(int index, const Match& match, int partnerColor, bool teamColors, bool cpu) {
    if (index == match.partnerSlot) return partnerColor;
    return index != 0 && teamColors && cpu ? kHudGray : -1;
}

// A Continue on a team stage: the game has emptied slots 1..3 and will load the same match again without setting
// the stage up. Puts back the partner saved after Join. False when there is nothing to put back.
inline bool RestoreTeamPartner(uint8_t* mode, uint8_t* corps, const uint8_t* savedPartner, int fighters) {
    if (mode[kCorpsKind] != kCorpsStream || Slot(mode, 1)[kState] != kStateNone) return false;
    uint8_t* partner = Slot(mode, 1);
    std::memcpy(partner, savedPartner, kSlotSize);
    partner[kStock] = Slot(mode, 0)[kStock];  // a Continue: everyone starts over
    for (int i = 2; i < fighters; ++i) Slot(mode, i)[kState] = kStateNone;
    corps[kCorpsFirstSlot] = 2;
    SetCoopRules(mode, fighters);
    return true;
}

// The partner's color: the chosen one (`preferred`, or -1), else the default, else the next - never the one player 1
// wears on the same fighter. Enemies do not count; they move instead (MoveDuplicateColors).
inline int PickColor(const uint8_t* mode, int fighter, int colors, int preferred = -1) {
    const uint8_t* player = Slot(mode, 0);
    if (preferred >= 0 && preferred < colors &&
        (player[kCharacter] != fighter || player[kColor] != preferred)) {
        return preferred;
    }
    for (int color = 0; color < colors; ++color) {
        if (player[kCharacter] != fighter || player[kColor] != color) return color;
    }
    return 0;
}

// Every enemy wearing player 1's or the partner's costume changes to one that nobody of its character wears.
// `colorsOf(fighter)` is the number of colors, `colorFileOf(fighter, color)` the file a color loads. Returns how many
// enemies changed. A team stage's waves are not in these slots yet: see MoveWaveColors.
template <typename ColorsOf, typename ColorFileOf>
int MoveDuplicateColors(uint8_t* mode, int partnerSlot, ColorsOf&& colorsOf, ColorFileOf&& colorFileOf) {
    const auto wears = [&](int i, int fighter, int color) {
        const uint8_t* slot = Slot(mode, i);
        return slot[kState] != kStateNone && slot[kCharacter] == fighter && slot[kColor] == color;
    };
    int moved = 0;
    for (int i = 1; i < kSlotCount; ++i) {
        uint8_t* enemy = Slot(mode, i);
        if (i == partnerSlot || enemy[kState] == kStateNone) continue;
        const int fighter = enemy[kCharacter];
        if (!wears(0, fighter, enemy[kColor]) && !wears(partnerSlot, fighter, enemy[kColor])) continue;
        const int colors = colorsOf(fighter);
        for (int color = 0; color < colors; ++color) {
            bool used = false;
            for (int j = 0; j < kSlotCount; ++j) used = used || (j != i && wears(j, fighter, color));
            if (used) continue;
            enemy[kColor] = static_cast<uint8_t>(color);
            enemy[kColorFile] = static_cast<uint8_t>(colorFileOf(fighter, color));
            ++moved;
            break;
        }
    }
    return moved;
}

// A team stage's waves take their costumes from the corps list. The game already leaves out player 1's when the team
// plays his fighter; do the same for the partner's, dealing the other colors out in turn as the game does. Returns how
// many members wore the partner's color.
template <typename ColorsOf>
int MoveWaveColors(const uint8_t* mode, uint8_t* corps, int partnerSlot, ColorsOf&& colorsOf) {
    const uint8_t* player = Slot(mode, 0);
    const uint8_t* partner = Slot(mode, partnerSlot);
    const int members = std::min<int>(corps[kCorpsMembers], kCorpsMaxMembers);
    const int team = corps[kCorpsCharacter];
    if (partner[kCharacter] != team) return 0;
    const auto color = [&](int i) -> uint8_t& { return corps[kCorpsCharacter + i * kCorpsMember + kCorpsColor]; };
    int clashes = 0;
    for (int i = 0; i < members; ++i) clashes += color(i) == partner[kColor] ? 1 : 0;
    if (clashes == 0) return 0;
    std::vector<uint8_t> free;
    const int colors = colorsOf(team);
    for (int c = 0; c < colors; ++c) {
        if (c == partner[kColor] || (player[kCharacter] == team && c == player[kColor])) continue;
        free.push_back(static_cast<uint8_t>(c));
    }
    if (free.empty()) return 0;
    for (int i = 0; i < members; ++i) color(i) = free[static_cast<size_t>(i) % free.size()];
    return clashes;
}

// The lives the partner takes into the next stage: what was left, and one if the partner ran out, so that the
// partner stays in the run.
inline int CarriedStocks(int left) { return left < 1 ? 1 : left; }

}  // namespace ClassicCoop
