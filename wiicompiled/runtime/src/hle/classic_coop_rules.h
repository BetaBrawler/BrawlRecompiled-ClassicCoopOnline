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
constexpr uint32_t kCorpsCharacter = 0x24;   // of the first member; a Classic team is all one fighter
constexpr uint32_t kCorpsBytes = 0x38;

// gmPlayerInitData
constexpr uint32_t kCharacter = 0x00;
constexpr uint32_t kState = 0x01;
constexpr uint32_t kPlayerId = 0x02;
constexpr uint32_t kStock = 0x04;
constexpr uint32_t kColorFile = 0x05;
constexpr uint32_t kColor = 0x06;
constexpr uint32_t kController = 0x07;
constexpr uint32_t kStartPoint = 0x08;
constexpr uint32_t kTeam = 0x0B;
constexpr uint32_t kNameTag = 0x18;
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
};

inline bool Playable(int kind) {
    if (kind == kPokemonTrainer) return true;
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

enum class Verdict { Join, Disabled, NotAPlayerMatch, BreakTheTargets, TooManyFighters, NoEnemies };

// What to do with the stage the game has just set up.
struct Plan {
    Verdict verdict = Verdict::Disabled;
    bool teamStage = false;
    int enemies = 0;       // on screen at once
    int fighter = kLuigi;  // the partner's: the configured one unless the stage cannot take it
    int fighters() const { return 2 + enemies; }
};

// The partner's fighter: the configured one, except on a team stage, where it must differ from the team (the game could
// not tell their costumes apart) and, against a Kirby team, must leave its slot's extra memory areas to the fifth slot.
inline int ChooseFighter(int configured, int player, const std::vector<int>& enemyKinds, bool teamStage) {
    if (!teamStage) return configured;
    std::vector<int> candidates = {configured, player};
    candidates.insert(candidates.end(), enemyKinds.begin(), enemyKinds.end());
    candidates.push_back(kMario);
    candidates.push_back(kLuigi);
    const int team = Family(enemyKinds.front());
    for (const int kind : candidates) {
        if (Family(kind) == team || (team == kKirby && NeedsSubHeaps(kind))) continue;
        return kind;
    }
    return configured;
}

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
    plan.fighter = ChooseFighter(config.fighter, Slot(mode, 0)[kCharacter], enemyKinds, plan.teamStage);
    return plan;
}

// Where an enemy in `index` starts. Stages have four start points, so the fifth fighter shares one.
inline void PlaceEnemy(uint8_t* slot, int index) {
    slot[kPlayerId] = static_cast<uint8_t>(index);
    slot[kStartPoint] = static_cast<uint8_t>(std::min(index, 3));
    slot[kSlotIndex] = static_cast<uint8_t>(index);
}

inline void SetCoopRules(uint8_t* mode, int fighters) {
    mode[kIsTeams] = 1;
    mode[kRuleByte] &= static_cast<uint8_t>(~0x01);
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
    partner[kStock] = player[kStock];
    partner[kColorFile] = 0;
    partner[kColor] = 0;
    partner[kStartPoint] = 1;
    partner[kTeam] = kPlayerTeam;
    partner[kSlotIndex] = static_cast<uint8_t>(index);
    if (config.human) {
        int controller = config.port - 1;
        if (controller == player[kController]) controller = player[kController] == 1 ? 0 : 1;
        partner[kController] = static_cast<uint8_t>(controller);
        if (config.nameTag >= 0) partner[kNameTag] = static_cast<uint8_t>(config.nameTag);
    } else {
        partner[kController] = 0;
        partner[kNameTag] = 0;
        partner[kFlags1C] |= 0x20;  // as the game's own CPU allies
        partner[kCpuRank] = CpuRankForLevel(config.cpuLevel);
    }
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
    if (plan.teamStage) {
        for (int i = 1; i <= plan.enemies; ++i) from.push_back(i);
    } else {
        from = EnemySlots(mode);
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
    for (int i = 1; i < kMaxFighters; ++i) resetSlot(i);

    FillPartner(mode, kPartnerSlot, config, plan.fighter);

    int index = 2;
    for (const auto& copy : enemies) {
        uint8_t* slot = Slot(mode, index);
        std::memcpy(slot, copy.data(), kSlotSize);
        PlaceEnemy(slot, index);
        if (!plan.teamStage) {
            slot[kTeam] = kEnemyTeam;
            slot[kFlags1C] &= static_cast<uint8_t>(~0x20);
        }
        ++index;
    }
    if (plan.teamStage) corps[kCorpsFirstSlot] = 2;
    SetCoopRules(mode, index);
    return changed < 0 ? -1 : 2 + changed;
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
constexpr uint32_t kPadJump = 1u << 2;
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

// The match in the game's memory, as far as the later hooks need to recognise it.
struct Match {
    bool active = false;   // the partner is in it
    bool boss = false;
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
enum class Loaders { Vanilla, Boss, Five };

inline uint32_t LoaderMask(uint32_t mask, Loaders wanted, uint32_t& added) {
    constexpr uint32_t kFirstFour = 0x0Fu;
    constexpr uint32_t kBeyondFourth = 0x70u;
    constexpr uint32_t kBossMask = 0x03u;  // what the game asks for before the hands
    constexpr uint32_t kBossBit = 1u << kBossPartnerSlot;
    constexpr uint32_t kFifthBit = 1u << kFifthSlot;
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
    partner[kStock] = Slot(mode, 0)[kStock];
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
// enemies changed. A team stage's waves are not in these slots yet, and its partner is never the team's fighter.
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

}  // namespace ClassicCoop
