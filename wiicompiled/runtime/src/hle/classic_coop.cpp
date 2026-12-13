// Classic Mode 2-player co-op (vanilla RSBE01 rev 1), the partner in slot 2 on every stage but Break the
// Targets, including team stages and Stage 11 with five fighters on screen and the final boss.
//
// Choosing the partner (character select screen, sora_menu_sel_char): Classic Mode's screen gets a second panel. With a
// controller on port 2 it is player 2's; without one it is a CPU panel like Training's, which player 1 sets up. What
// is chosen there goes before classic_coop.ini, which still gives the first default and switches the feature off.
//
// The translated original of every hooked function always runs as well:
//   The screen's controller setup (0x806850F8): asks for two panels and finds the second controller.
//   The screen's panel creation (0x80685684): makes the second panel a CPU one when there is no second controller.
//   The screen's save on leaving (0x806846E0): reads what was chosen on the second panel.
//   sqSingleSimple's stage fighter setup (sora_scene 0x806E0BC8): writes the partner into the match's player slots
//     (classic_coop_rules.h). Settings: classic_coop.ini next to the executable, read again for every stage.
//   sqSingleSimple's Continue (sora_scene 0x806E13F4): puts the partner back on a team stage.
//   sqSingleSimple's final boss setup (sora_scene 0x806E15F4): puts the partner in player slot 4 (slots 2 and 3
//     are where the game reads Master Hand and Crazy Hand).
//   The match rule's constructor (sora_melee 0x809536a4): makes it track a fifth player (win check, KO refills).
//   The player loader mask (sora_melee 0x80944F1C): asks for the loader the game leaves out (player 5 on a stage,
//     player 4 against the hands), without which that fighter is never loaded.
//   The player loader update (sora_melee 0x80946004): lets player 4's loader start in the boss scene.
//   aiInput::update (sora_melee 0x808FE2F8): a CPU partner's controls against the hands.
//   IfPlayer's setup (main.dol 0x800E08A0): the damage panel colors.
//   The boss stage's rebirth operator (sora_melee 0x80950184): the partner's KOs don't use up player 1's reserve of
//     lives, so only player 1 running out ends the fight.
//   ftSlotManager's createSlot (sora_melee 0x8082C050): gives the fighter without memory of its own an extra heap.
//   Kirby's copy pool assignment and loading (sora_melee 0x808299AC, 0x8082A0AC): a fourth pool, at the top of the
//     extra memory, for a Kirby with four other players.
//   The same stage setup also keeps the players' costume colors: an enemy wearing one of them changes instead.
//
// REGISTER_NATIVE_FUNCTION_AS, not REGISTER_NATIVE_FUNCTION: only the _AS form keeps the translated original
// (func_XXXXXXXX) in the build, so the hook can call it.
//
// Break the Targets stays vanilla.
#include <bit>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "abi_bridge.h"
#include "hle/classic_coop_rules.h"
#include "memory.h"
#include "runtime_config.h"
#include "runtime_log.h"

extern "C" void func_806E0BC8(CpuContext* ctx);  // sqSingleSimple: stage fighter setup, translated
extern "C" void func_8004FF3C(CpuContext* ctx);  // gmPlayerInitData default(slot, index)
extern "C" void func_806E13F4(CpuContext* ctx);  // sqSingleSimple: Continue, translated
extern "C" void func_806E15F4(CpuContext* ctx);  // sqSingleSimple: final boss setup, translated
extern "C" void func_809536A4(CpuContext* ctx);  // the match rule's constructor (this, _), translated
extern "C" void func_80944F1C(CpuContext* ctx);  // sets which player loaders exist (manager, mask*), translated
extern "C" void func_808FE2F8(CpuContext* ctx);  // aiInput::update(this), a CPU fighter's controller, translated
extern "C" void func_80946004(CpuContext* ctx);  // player loader update(loader), translated
extern "C" void func_800E08A0(CpuContext* ctx);  // IfPlayer setup(this, parameters), translated
extern "C" void func_808299AC(CpuContext* ctx);  // Kirby's slot takes a copy pool for another slot
extern "C" void func_8082A0AC(CpuContext* ctx);  // loads Kirby's copy files for another slot
extern "C" void func_800E20CC(CpuContext* ctx);  // IfPlayer panel color(this, color, parameter)
extern "C" void func_8082C050(CpuContext* ctx);  // ftSlotManager::createSlot(kind, costume, _, slot), translated
extern "C" void func_800AF8D0(CpuContext* ctx);  // number of colors of (muSelchkind)
extern "C" void func_800AF708(CpuContext* ctx);  // gmCharacterKind -> muSelchkind
extern "C" void func_800AF93C(CpuContext* ctx);  // color file number of (muSelchkind, color)
extern "C" void func_806850F8(CpuContext* ctx);  // character select: which controller each panel has, translated
extern "C" void func_80685684(CpuContext* ctx);  // character select: creates a panel (task, index, ...), translated
extern "C" void func_806846E0(CpuContext* ctx);  // character select: saves the panels' choices (task), translated
extern "C" void func_8002AE48(CpuContext* ctx);  // gfPadSystem::getSysPadStatus(this, port, status)
extern "C" void func_80950184(CpuContext* ctx);  // the boss stage's rebirth operator update(this), translated
extern "C" void func_800259A4(CpuContext* ctx);  // gfMemoryPool::create(memory, size, name)
extern "C" void func_800262FC(CpuContext* ctx);  // sets up a pool's allocator (pool, heap type, 0)
extern "C" void func_80024458(CpuContext* ctx);  // registers (heap type, pool) with gfHeapManager

namespace ClassicCoop {

constexpr uint32_t kGameGlobalPointer = 0x805A00E0u;
constexpr uint32_t kGlobalModeMelee = 0x08u;
constexpr uint32_t kGlobalCorps = 0x3Cu;
constexpr uint32_t kGlobalSelChar = 0x10u;
constexpr uint32_t kGlobalAdventure = 0x30u;
// The boss stage runs the adventure mode's rules: P1's spare lives are a reserve (lives - 1), and one rebirth operator
// per player takes one from it for every KO'd fighter it brings back.
constexpr uint32_t kAdventureReserve = 0x5FAu;  // s8
constexpr uint32_t kRebirthState = 0x40u;       // 1: KO'd, 2: waiting, 3: coming back
constexpr uint32_t kRebirthPlayer = 0x50u;      // the player's record
constexpr uint32_t kRebirthPlayerSlot = 0x48u;  // in that record
constexpr uint32_t kRebirthBytes = 0x68u;
// The character select screen's task
constexpr uint32_t kSelTaskPanels = 0x648u;      // how many panels it creates: Classic Mode 1, Training 2
constexpr uint32_t kSelTaskBytes = 0x650u;
constexpr uint32_t kPadSystemPointer = 0x805A0040u;
constexpr uint32_t kPadStatusError = 0x38u;      // in gfPadStatus; 0: a controller is there
// aiInput (a CPU fighter's controller): what the fighter reads from it, and which fighter it drives
constexpr uint32_t kAiButtons = 0x0Cu;
constexpr uint32_t kAiStickX = 0x10u;
constexpr uint32_t kAiStickY = 0x14u;
constexpr uint32_t kAiSubStickX = 0x18u;
constexpr uint32_t kAiSubStickY = 0x1Cu;
constexpr uint32_t kAiFlags = 0x3Cu;          // u16; 0x8000: a CPU drives it
constexpr uint32_t kAiPlayer = 0x42u;         // player number; 7 more for a second fighter (Nana)
constexpr uint32_t kAiInputBytes = 0x44u;
// aiMgr: a record per fighter with its position
constexpr uint32_t kAiManagerPointer = 0x80B8A2D8u;
constexpr uint32_t kAiRecords = 0xF8u;
constexpr uint32_t kAiRecordSize = 0x1C4u;
constexpr uint32_t kAiRecordPosition = 0x5Cu;
// emManager (sora_enemy): the stage's enemies, the hands among them
constexpr uint32_t kEnemyManagerPointer = 0x94229290u;
constexpr uint32_t kEnemyEntrySize = 0x18u;
constexpr uint32_t kEnemyKind = 0xACu;
constexpr uint32_t kEnemyMasterHand = 0x3Bu;
constexpr uint32_t kEnemyCrazyHand = 0x3Cu;

constexpr uint32_t kRulePlayerCount = 0x104u;  // stOperatorRuleMelee: how many players it keeps track of

// The extra fighter heap: MEM2 above the game's arena (ends 0x94000000) and above the translated modules' homes
// (projects/brawl/module_layout.json ends 0x94BA1FE0), inside the 128 MB the runtime maps. The console has nothing
// there, so no game allocation can land in it.
constexpr uint32_t kHeapAddress = 0x94C00000u;
constexpr uint32_t kHeapRegionSize = 0x00700000u;  // the extra heap, then Kirby's extra copy pool
constexpr uint32_t kKirbyPoolSize = 0x000B4000u;   // one of Kirby's copy pools (0x99000) plus its small file's share
constexpr uint32_t kHeapSize = kHeapRegionSize - kKirbyPoolSize;  // one vanilla fighter needs 0x62D000 at most
constexpr uint32_t kHeapName = kHeapAddress + kHeapRegionSize;
constexpr uint32_t kKirbyPoolAddress = kHeapAddress + kHeapSize;
constexpr uint32_t kKirbyPoolName = kHeapName + 0x10u;
constexpr uint32_t kHeapType = 0x3Bu;            // unused by the vanilla game
constexpr uint32_t kHeapTypes = 0x48u;
// Fighter slot fields for Kirby's copies: three pools of {heap type, owner slot number, owner kind, pointer, index}.
constexpr uint32_t kFtSlotManager = 0x80B87C50u;  // pointer to ftSlotManager {slots, count}
constexpr uint32_t kFtSlotNumber = 0x174u;
constexpr uint32_t kFtSlotCopyPools = 0x490u;
constexpr uint32_t kCopyPoolStride = 0x14u;
constexpr uint32_t kCopyPoolOwner = 0x04u;
constexpr uint32_t kCopyPoolKind = 0x08u;
constexpr uint32_t kCopyPoolIndex = 0x10u;
constexpr int kCopyPools = 3;
constexpr uint32_t kKirbySmallHeapType = 0x20u;  // FighterKirbyResource1
constexpr uint32_t kHeapTable = 0x80494958u;     // gfHeapManager: 16 bytes per heap type, pool at +4
constexpr uint32_t kFighter4Resource = 0x15u;    // what slots 4 and up use in vanilla

// ftSlotManager / ftSlot
constexpr uint32_t kFtSlotSize = 0x4D4u;
constexpr uint32_t kFtSlotFree = 0x15Du;
constexpr uint32_t kFtSlotInstanceHeap = 0x164u;
constexpr uint32_t kFtSlotResourceHeap = 0x168u;
constexpr uint32_t kFtSlotSubHeapIds[] = {0x490u, 0x4A4u, 0x4B8u, 0x4CCu};

// What the last stage setup did, for the other hooks.
static Match g_match;
static uint8_t g_partner[kSlotSize] = {};  // as joined, for a Continue on a team stage
static int g_partnerHudColor = kHudBlue;
static uint32_t g_addedLoaders = 0;
static CssPick g_pick;              // from the last Classic Mode character select screen
static bool g_twoPanels = false;    // that screen has our second panel
static bool g_cpuPanel = false;     // and it is a CPU one

// The heaps a fighter slot had before it was moved to ours.
struct SlotHeaps {
    bool saved = false;
    uint32_t instance = 0;
    uint32_t resource = 0;
    uint32_t sub[4] = {};
};
static SlotHeaps g_slotHeaps[kSlotCount];

static Config LoadConfig() {
    const auto directory = RuntimeConfigFile::ExecutableDirectory();
    if (!directory) return Config{};
    const auto path = *directory / "classic_coop.ini";
    std::ifstream file(path);
    if (!file) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no classic_coop.ini next to the executable, using the defaults\n");
        return Config{};
    }
    std::vector<std::string> warnings;
    const Config config = ParseConfig(file, warnings);
    for (const std::string& warning : warnings) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: classic_coop.ini: %s\n", warning.c_str());
    }
    return config;
}

static uint32_t Call(CpuContext* ctx, void (*function)(CpuContext*), uint32_t r3, uint32_t r4 = 0, uint32_t r5 = 0) {
    ctx->gpr[3] = r3;
    ctx->gpr[4] = r4;
    ctx->gpr[5] = r5;
    function(ctx);
    return ctx->gpr[3];
}

static const char* Reason(Verdict verdict) {
    switch (verdict) {
    case Verdict::Disabled: return "disabled";
    case Verdict::NotAPlayerMatch: return "no human in slot 1";
    case Verdict::BreakTheTargets: return "Break the Targets";
    case Verdict::TooManyFighters: return "more than five fighters";
    case Verdict::NoEnemies: return "no enemies";
    case Verdict::Join: break;
    }
    return "";
}

// The guest address of a structure GameGlobal points to, or 0.
static uint32_t GameGlobalMember(uint32_t offset, uint32_t size) {
    if (!Memory::Contains(kGameGlobalPointer, 4)) return 0;
    const uint32_t global = Memory::Read32(kGameGlobalPointer);
    if (global == 0 || !Memory::Contains(global + offset, 4)) return 0;
    const uint32_t address = Memory::Read32(global + offset);
    return address != 0 && Memory::Contains(address, size) ? address : 0;
}

// The match's gmGlobalModeMelee if the partner is in it, else nullptr.
static const uint8_t* OurMatch() {
    if (!g_match.active) return nullptr;
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return nullptr;
    const uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    return IsMatch(mode, g_match) ? mode : nullptr;
}

static uint32_t g_bossFrame = 0;
static int g_bossCpuLevel = 9;
static bool g_loggedHand = false;

static float ReadFloat(uint32_t address) { return std::bit_cast<float>(Memory::Read32(address)); }
static void WriteFloat(uint32_t address, float value) { Memory::Write32(address, std::bit_cast<uint32_t>(value)); }

// The word at `address`, if it points to `size` readable bytes, else 0.
static uint32_t ReadPointer(uint32_t address, uint32_t size) {
    if (!Memory::Contains(address, 4)) return 0;
    const uint32_t target = Memory::Read32(address);
    return target != 0 && Memory::Contains(target, size) ? target : 0;
}

// An enemy's position: its module accesser (+0x60), the module list (+0xD8), the posture module (+0xC), m_pos.
static bool EnemyPosition(uint32_t enemy, Point& position) {
    const uint32_t accesser = ReadPointer(enemy + 0x60u, 0xDCu);
    const uint32_t modules = accesser ? ReadPointer(accesser + 0xD8u, 0x10u) : 0;
    const uint32_t posture = modules ? ReadPointer(modules + 0x0Cu, 0x18u) : 0;
    if (posture == 0) return false;
    position = {ReadFloat(posture + 0x0Cu), ReadFloat(posture + 0x10u)};
    return true;
}

// The hand closest to `self`.
static bool NearestHand(Point self, Point& nearest) {
    const uint32_t manager = ReadPointer(kEnemyManagerPointer, 8);
    if (manager == 0) return false;
    const uint32_t count = Memory::Read32(manager);
    if (count > 256) return false;
    const uint32_t entries = ReadPointer(manager + 4, count * kEnemyEntrySize);
    if (entries == 0) return false;
    bool found = false;
    float best = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t entry = entries + i * kEnemyEntrySize;
        if (*Memory::GetPointer(entry, 1) == 0) continue;
        const uint32_t enemy = ReadPointer(entry + 0x14u, kEnemyKind + 4);
        if (enemy == 0) continue;
        const uint32_t kind = Memory::Read32(enemy + kEnemyKind);
        Point position;
        if ((kind != kEnemyMasterHand && kind != kEnemyCrazyHand) || !EnemyPosition(enemy, position)) continue;
        const float dx = position.x - self.x;
        const float dy = position.y - self.y;
        const float distance = dx * dx + dy * dy;
        if (!found || distance < best) {
            found = true;
            best = distance;
            nearest = position;
        }
    }
    return found;
}

// After the game's CPU has set its controls for the frame: against the hands, replace the partner's.
static void DrivePartner(uint32_t ai) {
    if (!g_match.boss || !Memory::Contains(ai, kAiInputBytes)) return;
    if (*Memory::GetPointer(ai + kAiPlayer, 1) != g_match.partnerSlot) return;
    if ((*Memory::GetPointer(ai + kAiFlags, 1) & 0x80) == 0) return;  // not a CPU
    const uint8_t* mode = OurMatch();
    if (mode == nullptr || Slot(mode, g_match.partnerSlot)[kState] != kStateCpu) return;

    const uint32_t manager = ReadPointer(kAiManagerPointer, 0x388u);
    const uint32_t records = manager ? ReadPointer(manager + kAiRecords, 14u * kAiRecordSize) : 0;
    if (records == 0) return;
    const uint32_t record = records + static_cast<uint32_t>(g_match.partnerSlot) * kAiRecordSize;
    const Point self{ReadFloat(record + kAiRecordPosition), ReadFloat(record + kAiRecordPosition + 4)};

    ++g_bossFrame;
    Point hand;
    if (!NearestHand(self, hand)) {
        if (g_bossFrame == 600) RT_LOGF(RT_TAG_HLE, "classic co-op: partner AI: no hand found\n");
        return;
    }
    const PadState pad = FightHand(self, hand, g_bossFrame, g_bossCpuLevel);
    if (!pad.drive) return;
    if (!g_loggedHand) {
        g_loggedHand = true;
        RT_LOGF(RT_TAG_HLE, "classic co-op: partner AI goes for the hand at (%.1f, %.1f) from (%.1f, %.1f)\n",
                hand.x, hand.y, self.x, self.y);
    }
    WriteFloat(ai + kAiStickX, pad.x);
    WriteFloat(ai + kAiStickY, pad.y);
    WriteFloat(ai + kAiSubStickX, 0.0f);
    WriteFloat(ai + kAiSubStickY, 0.0f);
    Memory::Write32(ai + kAiButtons, (Memory::Read32(ai + kAiButtons) & 0x8000u) | pad.buttons);
}

static void ResetSlot(CpuContext* ctx, uint32_t modeAddress, int index) {
    Call(ctx, func_8004FF3C, modeAddress + kSlotBase + static_cast<uint32_t>(index) * kSlotSize,
         static_cast<uint32_t>(index));
}

// Classic Mode only ever sets up slots 0..3, so what the last match left beyond them has to be cleared here.
static void ClearExtraSlots(CpuContext* ctx) {
    g_match = Match{};
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    const uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    for (int i = kFifthSlot; i < kSlotCount; ++i) {
        if (Slot(mode, i)[kState] != kStateNone) ResetSlot(ctx, modeAddress, i);
    }
}

// Gives the partner a costume no other fighter of the same character wears, and remembers the match.
static void Remember(CpuContext* ctx, uint8_t* mode, const Config& config, const Plan& plan, bool boss,
                     int changedSlot = -1) {
    const int partnerSlot = boss ? kBossPartnerSlot : kPartnerSlot;
    const auto colorsOf = [&](int fighter) {
        const uint32_t selectKind = Call(ctx, func_800AF708, static_cast<uint32_t>(fighter));
        return selectKind == 0x28 ? 0 : static_cast<int>(Call(ctx, func_800AF8D0, selectKind));
    };
    const auto colorFileOf = [&](int fighter, int color) {
        const uint32_t selectKind = Call(ctx, func_800AF708, static_cast<uint32_t>(fighter));
        return selectKind == 0x28 ? 0 : Call(ctx, func_800AF93C, selectKind, color);
    };
    const int colors = colorsOf(plan.fighter);
    const int color = PickColor(mode, plan.fighter, colors, plan.fighter == config.fighter ? config.color : -1);
    uint8_t* partner = Slot(mode, partnerSlot);
    partner[kColor] = static_cast<uint8_t>(color);
    partner[kColorFile] = static_cast<uint8_t>(colors > 0 ? colorFileOf(plan.fighter, color) : 0);
    if (changedSlot >= 0) {  // its color file was its old fighter's
        uint8_t* enemy = Slot(mode, changedSlot);
        const int fighter = enemy[kCharacter];
        enemy[kColorFile] = static_cast<uint8_t>(colorsOf(fighter) > 0 ? colorFileOf(fighter, enemy[kColor]) : 0);
    }
    const int moved = MoveDuplicateColors(mode, partnerSlot, colorsOf, colorFileOf);
    if (moved > 0) RT_LOGF(RT_TAG_HLE, "classic co-op: %d enemy costume(s) changed to keep the players' colors\n", moved);

    g_match.active = true;
    g_match.boss = boss;
    g_match.teamStage = plan.teamStage;
    g_match.fighters = boss ? 2 : plan.fighters();
    g_match.partnerSlot = partnerSlot;
    g_match.fighter = static_cast<uint8_t>(plan.fighter);
    g_match.gameMode = static_cast<uint8_t>(mode[kGameModeByte] >> 2);
    g_match.stageKind = StageKindOf(mode);
    g_partnerHudColor = config.hudColor;
    std::memcpy(g_partner, partner, kSlotSize);

    RT_LOGF(RT_TAG_HLE, "classic co-op: partner joined: fighter 0x%02X, %s, level %d, controller %u, %d fighters%s\n",
            plan.fighter, config.human ? "human" : "CPU", config.cpuLevel,
            static_cast<unsigned>(partner[kController]), g_match.fighters,
            boss ? " (final boss)" : plan.teamStage ? " (team stage)" : "");
}

static void AddPartner(CpuContext* ctx) {
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    const uint32_t corpsAddress = GameGlobalMember(kGlobalCorps, kCorpsBytes);
    uint8_t* corps = corpsAddress != 0 ? Memory::GetPointer(corpsAddress, kCorpsBytes) : nullptr;

    const Config config = ApplyPick(LoadConfig(), g_pick);
    const Plan plan = MakePlan(mode, corps, config);
    if (plan.verdict != Verdict::Join) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no partner on this stage: %s\n", Reason(plan.verdict));
        return;
    }
    const int changedSlot =
        Join(mode, corps, config, plan, [&](int index) { ResetSlot(ctx, modeAddress, index); });
    if (changedSlot >= 0) {
        RT_LOGF(RT_TAG_HLE,
                "classic co-op: five fighter families: enemy in player %d's place now plays 0x%02X, partner keeps 0x%02X\n",
                changedSlot + 1, Slot(mode, changedSlot)[kCharacter], plan.fighter);
    }
    if (plan.fighter != config.fighter) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: fighter 0x%02X cannot join this stage, the partner plays 0x%02X\n",
                config.fighter, plan.fighter);
    }
    Remember(ctx, mode, config, plan, false, changedSlot);
}

static void AddBossPartner(CpuContext* ctx) {
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);

    const Config config = ApplyPick(LoadConfig(), g_pick);
    const Plan plan = MakeBossPlan(mode, config);
    if (plan.verdict != Verdict::Join) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no partner on the final boss: %s\n", Reason(plan.verdict));
        return;
    }
    JoinBoss(mode, config, plan, [&](int index) { ResetSlot(ctx, modeAddress, index); });
    Remember(ctx, mode, config, plan, true);
    g_bossFrame = 0;
    g_bossCpuLevel = config.cpuLevel;
    g_loggedHand = false;
}

static void RestoreAfterContinue() {
    if (!g_match.active || !g_match.teamStage) return;
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    const uint32_t corpsAddress = GameGlobalMember(kGlobalCorps, kCorpsBytes);
    if (modeAddress == 0 || corpsAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    if (StageKindOf(mode) != g_match.stageKind) return;
    if (RestoreTeamPartner(mode, Memory::GetPointer(corpsAddress, kCorpsBytes), g_partner, g_match.fighters)) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: Continue: partner restored on the team stage\n");
    }
}

// Creates the extra fighter heap the first time it is needed; it then stays for the rest of the run.
// Makes a memory pool at a fixed place and registers it under a gfHeapManager heap type, unless it is there already.
// False if something else holds the type.
static bool EnsurePool(CpuContext* ctx, uint32_t type, uint32_t address, uint32_t size, uint32_t nameAddress,
                       const char* name) {
    const uint32_t entry = kHeapTable + type * 16u;
    if (!Memory::Contains(entry, 16) || !Memory::Contains(kHeapAddress, kHeapRegionSize + 32)) return false;
    const uint32_t pool = Memory::Read32(entry + 4);
    if (pool == address) return true;
    if (pool != 0) return false;
    std::memcpy(Memory::GetPointer(nameAddress, 16), name, std::strlen(name) + 1);
    Call(ctx, func_800259A4, address, size, nameAddress);
    Memory::Write8(address + 0x24u, 1);  // as gfHeapManager::createHeap does
    Call(ctx, func_80024458, type, address);
    Call(ctx, func_800262FC, address, type, 0);
    RT_LOGF(RT_TAG_HLE, "classic co-op: %s heap: type 0x%02X, %u bytes at 0x%08X\n", name, type, size, address);
    return true;
}

static bool EnsureHeap(CpuContext* ctx) {
    return EnsurePool(ctx, kHeapType, kHeapAddress, kHeapSize, kHeapName, "ClassicCoop");
}

// Kirby keeps one copy pool per other player, and the game makes three. With five fighters he has four others, and
// the game hands the fourth "pool -1", whose heap is garbage. Give that one a pool of its own.
struct KirbyOverflow {
    uint32_t kirby = 0;    // Kirby's fighter slot
    uint32_t other = 0;    // the slot number of the player without a pool
    uint32_t type = 0;     // heap type of the extra pool
};
static KirbyOverflow g_kirbyOverflow;

static uint32_t KirbyPoolField(uint32_t kirby, int pool, uint32_t field) {
    return kirby + kFtSlotCopyPools + static_cast<uint32_t>(pool) * kCopyPoolStride + field;
}

// The game has no spare heap type, but each fighter slot has names for three copy pools that only a Kirby in that slot
// uses. A Kirby with four others is the only Kirby, so borrow the second name of another slot: slot 0's, or slot 2's
// when Kirby is in slot 0. (A Kirby in the fifth slot borrows slot 1's names, which this leaves alone.)
static bool EnsureKirbyPool(CpuContext* ctx, uint32_t kirby) {
    if (!Memory::Contains(kFtSlotManager, 4)) return false;
    const uint32_t manager = Memory::Read32(kFtSlotManager);
    if (!Memory::Contains(manager, 8)) return false;
    const uint32_t slots = Memory::Read32(manager);
    const uint32_t lender = Memory::Read32(kirby + kFtSlotNumber) == 0 ? 2 : 0;
    const uint32_t nameOfPool = slots + lender * kFtSlotSize + kFtSlotSubHeapIds[1];
    if (!Memory::Contains(nameOfPool, 4)) return false;
    const uint32_t type = Memory::Read32(nameOfPool);
    if (type >= kHeapTypes) return false;
    const CpuContext saved = *ctx;  // the calls below use the arguments' registers
    const bool ready = EnsurePool(ctx, type, kKirbyPoolAddress, kKirbyPoolSize, kKirbyPoolName, "CoopKirby");
    *ctx = saved;
    g_kirbyOverflow.type = type;
    return ready;
}

// The game gives Kirby (r3) a copy pool for another player's slot (r4).
static void AssignCopyPool(CpuContext* ctx) {
    const uint32_t kirby = ctx->gpr[3];
    const uint32_t other = ctx->gpr[4];
    if (!Memory::Contains(kirby, kFtSlotSize) || !Memory::Contains(other, kFtSlotSize)) {
        func_808299AC(ctx);
        return;
    }
    const uint32_t number = Memory::Read32(other + kFtSlotNumber);
    bool full = true;
    for (int pool = 0; pool < kCopyPools; ++pool) {
        const uint32_t owner = Memory::Read32(KirbyPoolField(kirby, pool, kCopyPoolOwner));
        full = full && owner != 0xFFFFFFFFu && owner != number;
    }
    if (!full) {
        if (g_kirbyOverflow.kirby == kirby && g_kirbyOverflow.other == number) g_kirbyOverflow.kirby = 0;
        func_808299AC(ctx);
        return;
    }
    if (!EnsureKirbyPool(ctx, kirby)) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no copy pool for player %u: Kirby cannot copy them\n", number + 1);
        return;
    }
    // Let the game register the player as if the first pool were free, then give that pool back to its owner. The
    // load below swaps the extra pool in.
    const uint32_t ownerField = KirbyPoolField(kirby, 0, kCopyPoolOwner);
    const uint32_t kindField = KirbyPoolField(kirby, 0, kCopyPoolKind);
    const uint32_t costumeField = KirbyPoolField(kirby, 0, kCopyPoolIndex);
    const uint32_t owner = Memory::Read32(ownerField);
    const uint32_t kind = Memory::Read32(kindField);
    const uint32_t index = Memory::Read32(costumeField);
    Memory::Write32(ownerField, 0xFFFFFFFFu);
    func_808299AC(ctx);
    Memory::Write32(ownerField, owner);
    Memory::Write32(kindField, kind);
    Memory::Write32(costumeField, index);
    g_kirbyOverflow.kirby = kirby;
    g_kirbyOverflow.other = number;
    RT_LOGF(RT_TAG_HLE, "classic co-op: Kirby copies player %u from the extra copy pool\n", number + 1);
}

// The game loads Kirby's copy files for one player: r3 Kirby's slot, r4 their slot number, r6 which of the three
// small-file heaps (types 0x20..0x22), r7 the pool.
static void LoadCopy(CpuContext* ctx) {
    const uint32_t kirby = ctx->gpr[3];
    const uint32_t pool = ctx->gpr[7];
    if (g_kirbyOverflow.kirby != kirby || g_kirbyOverflow.other != ctx->gpr[4] ||
        pool >= static_cast<uint32_t>(kCopyPools) || !Memory::Contains(kirby, kFtSlotSize) ||
        Memory::Read32(KirbyPoolField(kirby, static_cast<int>(pool), kCopyPoolOwner)) == ctx->gpr[4]) {
        func_8082A0AC(ctx);
        return;
    }
    // Both files go to the extra pool: the name the game reads for the pool, and the small-file heap it computes.
    const uint32_t nameField = KirbyPoolField(kirby, static_cast<int>(pool), 0);
    const uint32_t name = Memory::Read32(nameField);
    Memory::Write32(nameField, g_kirbyOverflow.type);
    ctx->gpr[6] = g_kirbyOverflow.type - kKirbySmallHeapType;
    func_8082A0AC(ctx);
    Memory::Write32(nameField, name);
}

// The match rule tracks players 1..4 (7 in Multi-Man Brawl). A fifth fighter it does not track neither counts as
// alive, so the stage is won while it still stands, nor gets the wait before its slot is refilled after a KO set
// (it keeps the initial 8888 frames), so a team stage goes on with two enemies.
static void TrackFifthPlayer(uint32_t rule) {
    if (OurMatch() == nullptr || g_match.boss || g_match.fighters <= kFifthSlot) return;
    if (!Memory::Contains(rule + kRulePlayerCount, 4) || Memory::Read32(rule + kRulePlayerCount) != 4) return;
    Memory::Write32(rule + kRulePlayerCount, static_cast<uint32_t>(g_match.fighters));
    RT_LOGF(RT_TAG_HLE, "classic co-op: the match rule tracks %d players\n", g_match.fighters);
}

// Against the hands the partner has its own lives (its match slot's count, which the game already lowers at each of
// its KOs) and P1 keeps the whole reserve, so only P1 running out ends the fight. The original update runs with the
// reserve reading empty, which brings a fighter other than P1's back without taking a life or ending anything.
static void UpdateRebirth(CpuContext* ctx) {
    const uint32_t rebirth = ctx->gpr[3];
    const uint8_t* mode = OurMatch();
    const uint32_t player = mode != nullptr && g_match.boss && Memory::Contains(rebirth, kRebirthBytes)
                                ? ReadPointer(rebirth + kRebirthPlayer, kRebirthPlayerSlot + 4)
                                : 0;
    const uint32_t adventure =
        player != 0 && Memory::Read32(player + kRebirthPlayerSlot) == static_cast<uint32_t>(g_match.partnerSlot)
            ? GameGlobalMember(kGlobalAdventure, kAdventureReserve + 1)
            : 0;
    if (adventure == 0) {
        func_80950184(ctx);
        return;
    }
    uint8_t* state = Memory::GetPointer(rebirth + kRebirthState, 1);
    const int lives = static_cast<int8_t>(Slot(mode, g_match.partnerSlot)[kStock]);
    if (*state == 1) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: partner KO'd, %d lives left, P1's reserve stays %d\n", lives,
                static_cast<int8_t>(*Memory::GetPointer(adventure + kAdventureReserve, 1)));
    }
    if (lives <= 0 && *state >= 1 && *state <= 3) *state = 0;  // out: stays KO'd
    uint8_t* reserve = Memory::GetPointer(adventure + kAdventureReserve, 1);
    const uint8_t kept = *reserve;
    *reserve = 0;
    func_80950184(ctx);
    *reserve = kept;
}

// The player whose fighter the current match has no memory for: the fifth on a stage, the partner against the
// hands (that scene only has fighter heaps for two). -1 when the match needs no help.
static int ExtraSlot() {
    if (OurMatch() == nullptr) return -1;
    if (g_match.boss) return g_match.partnerSlot;
    return g_match.fighters > kFifthSlot ? kFifthSlot : -1;
}

static void RestoreSlotHeaps(uint32_t slot, SlotHeaps& heaps) {
    if (!heaps.saved || Memory::Read32(slot + kFtSlotResourceHeap) != kHeapType) return;
    Memory::Write32(slot + kFtSlotInstanceHeap, heaps.instance);
    Memory::Write32(slot + kFtSlotResourceHeap, heaps.resource);
    for (int i = 0; i < 4; ++i) Memory::Write32(slot + kFtSlotSubHeapIds[i], heaps.sub[i]);
    heaps.saved = false;
}

// Before the game creates a fighter slot (r3 manager, r4 fighter kind, r7 slot asked for).
static void PrepareExtraSlot(CpuContext* ctx) {
    const uint32_t manager = ctx->gpr[3];
    const uint32_t kind = ctx->gpr[4];
    const int index = static_cast<int32_t>(ctx->gpr[7]);
    if (index < kBossPartnerSlot || index > kFifthSlot || !Memory::Contains(manager, 8)) return;
    const uint32_t slots = Memory::Read32(manager);
    if (static_cast<int32_t>(Memory::Read32(manager + 4)) <= index ||
        !Memory::Contains(slots, static_cast<uint32_t>(index + 1) * kFtSlotSize)) {
        return;
    }
    const uint32_t slot = slots + static_cast<uint32_t>(index) * kFtSlotSize;
    if (*Memory::GetPointer(slot + kFtSlotFree, 1) != 1) return;

    SlotHeaps& heaps = g_slotHeaps[index];
    if (ExtraSlot() != index) {
        RestoreSlotHeaps(slot, heaps);  // back to vanilla for other matches
        return;
    }

    const CpuContext saved = *ctx;  // the calls below use the arguments' registers
    const bool ready = EnsureHeap(ctx);
    *ctx = saved;
    if (!ready) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no extra heap (type 0x%02X is taken); player %d uses the game's\n",
                kHeapType, index + 1);
        return;
    }
    if (Memory::Read32(slot + kFtSlotResourceHeap) != kHeapType) {
        heaps.saved = true;
        heaps.instance = Memory::Read32(slot + kFtSlotInstanceHeap);
        heaps.resource = Memory::Read32(slot + kFtSlotResourceHeap);
        for (int i = 0; i < 4; ++i) heaps.sub[i] = Memory::Read32(slot + kFtSlotSubHeapIds[i]);
    }
    Memory::Write32(slot + kFtSlotInstanceHeap, kHeapType);
    Memory::Write32(slot + kFtSlotResourceHeap, kHeapType);
    // Kirby (kind 6) and Pokemon Trainer (0x1D/0x1F/0x21) need names for their extra areas: borrow slot 2's, which
    // nobody uses when this fighter needs them (ChooseFighter and Join see to that on a stage; a hand is not a fighter).
    const bool subHeaps = kind == 6 || kind == 0x1D || kind == 0x1F || kind == 0x21;
    for (const uint32_t offset : kFtSlotSubHeapIds) {
        Memory::Write32(slot + offset, subHeaps ? Memory::Read32(slots + kFtSlotSize + offset) : 0xFF);
    }
    RT_LOGF(RT_TAG_HLE, "classic co-op: player %d (kind 0x%02X) loads into the extra heap\n", index + 1, kind);
}

// Before the game creates or drops player loaders (r4 points to the mask on the caller's stack).
static void PrepareLoaders(CpuContext* ctx) {
    const uint32_t address = ctx->gpr[4];
    if (!Memory::Contains(address, 4)) return;
    const int extra = ExtraSlot();
    const Loaders wanted = extra < 0 ? Loaders::Vanilla : g_match.boss ? Loaders::Boss : Loaders::Five;
    const uint32_t mask = Memory::Read32(address);
    const uint32_t changed = LoaderMask(mask, wanted, g_addedLoaders);
    if (changed == mask) return;
    Memory::Write32(address, changed);
    if ((changed & ~mask) != 0) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: asking the game for player %d's loader (mask 0x%08X -> 0x%08X)\n",
                extra + 1, mask, changed);
    }
}

// A loader for players 1..4 waits for that player's fighter heap before it loads anything. The boss scene has no
// heap for player 4, so for this one call the wait is told it is there; PrepareExtraSlot then gives the fighter ours.
static void UpdateLoader(CpuContext* ctx) {
    const uint32_t loader = ctx->gpr[3];
    const uint32_t entry = kHeapTable + kFighter4Resource * 16u;
    const bool help = g_match.boss && Memory::Contains(loader, 0x60) && Memory::Contains(entry, 16) &&
                      static_cast<int32_t>(Memory::Read32(loader + 0x48)) == ExtraSlot() &&
                      Memory::Read32(entry) == 0;
    if (help) Memory::Write32(entry, 1);
    func_80946004(ctx);
    if (help) Memory::Write32(entry, 0);
}

// After IfPlayer has set up a damage panel (ifPlayer, parameters: +4 slot state, +0xC player, +0x10 as passed on).
static void ColorPanel(CpuContext* ctx, uint32_t ifPlayer, uint32_t parameters) {
    if (OurMatch() == nullptr || !Memory::Contains(ifPlayer, 0x28) || !Memory::Contains(parameters, 0x14)) return;
    const int index = *Memory::GetPointer(parameters + 0x0C, 1);
    const bool teamColors = Memory::Read32(ifPlayer + 0x08) != 0;
    const bool cpu = Memory::Read32(parameters + 0x04) != 0;
    const int color = HudColor(index, g_match, g_partnerHudColor, teamColors, cpu);
    if (color < 0) return;
    Memory::Write32(ifPlayer + 0x24, static_cast<uint32_t>(color));
    const CpuContext saved = *ctx;
    Call(ctx, func_800E20CC, ifPlayer, static_cast<uint32_t>(color), Memory::Read32(parameters + 0x10));
    *ctx = saved;
}

// The character select screen's memory, if it is Classic Mode's, else nullptr.
static uint8_t* ClassicSelect() {
    const uint32_t address = GameGlobalMember(kGlobalSelChar, kSelBytes);
    if (address == 0) return nullptr;
    uint8_t* sel = Memory::GetPointer(address, kSelBytes);
    return sel[kSelMode] == kSelClassic ? sel : nullptr;
}

// Whether the game sees a controller on `port` (from 0). The status goes to a frame pushed on the guest stack.
static bool ControllerConnected(CpuContext* ctx, int port) {
    constexpr uint32_t kFrame = 0x100u;
    const uint32_t system = ReadPointer(kPadSystemPointer, 4);
    const uint32_t stack = ctx->gpr[1];
    const uint32_t frame = (stack - kFrame) & ~0xFu;
    if (system == 0 || !Memory::Contains(frame, kFrame)) return false;
    Memory::Write32(frame, stack);
    ctx->gpr[1] = frame;
    const uint32_t status = frame + 8;
    Memory::Write8(status + kPadStatusError, 0xFF);
    Call(ctx, func_8002AE48, system, static_cast<uint32_t>(port), status);
    ctx->gpr[1] = stack;
    return *Memory::GetPointer(status + kPadStatusError, 1) == 0;
}

// The screen is about to find out who controls its panels (r3 the task, r4 int controller[4]).
static void SetUpSelect(CpuContext* ctx) {
    const uint32_t task = ctx->gpr[3];
    const uint32_t controllers = ctx->gpr[4];
    g_twoPanels = false;
    g_cpuPanel = false;
    uint8_t* sel = ClassicSelect();
    const Config config = sel != nullptr ? ApplyPick(LoadConfig(), g_pick) : Config{};
    if (sel == nullptr || !config.enabled || !Memory::Contains(task, kSelTaskBytes) ||
        !Memory::Contains(controllers, 16) || Memory::Read32(task + kSelTaskPanels) != 1) {
        if (sel != nullptr) g_pick = CssPick{};
        func_806850F8(ctx);
        return;
    }
    Memory::Write32(task + kSelTaskPanels, 2);
    func_806850F8(ctx);

    const CpuContext saved = *ctx;
    const int first = static_cast<int32_t>(Memory::Read32(controllers));
    const int second = SecondController(first, [&](int port) { return ControllerConnected(ctx, port); });
    const uint32_t selectKind = Call(ctx, func_800AF708, static_cast<uint32_t>(config.fighter));
    *ctx = saved;
    Memory::Write32(controllers + 4, static_cast<uint32_t>(second));
    PresetPanel(sel, config, static_cast<uint8_t>(selectKind));
    g_twoPanels = true;
    g_cpuPanel = second < 0;
    if (g_cpuPanel) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: character select: no second controller, panel 2 is a CPU\n");
    } else {
        RT_LOGF(RT_TAG_HLE, "classic co-op: character select: player 2 on controller port %d\n", second + 1);
    }
}

// The screen is about to create a panel (r4 its number). Built as for Training, the second one is a CPU's.
static void CreatePanel(CpuContext* ctx) {
    uint8_t* sel = g_cpuPanel && ctx->gpr[4] == 1 ? ClassicSelect() : nullptr;
    if (sel == nullptr) {
        func_80685684(ctx);
        return;
    }
    sel[kSelMode] = kSelTraining;
    func_80685684(ctx);
    sel[kSelMode] = kSelClassic;
}

// The screen has saved its choices.
static void ReadSelect() {
    if (!g_twoPanels) return;
    const uint8_t* sel = ClassicSelect();
    if (sel == nullptr) return;
    g_pick = ReadPick(sel);
    if (!g_pick.valid) return;
    RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2: fighter 0x%02X, color %d, %s, level %d\n", g_pick.fighter,
            g_pick.color, g_pick.human ? "human" : "CPU", g_pick.level);
}

}  // namespace ClassicCoop

extern "C" void ClassicCoop_SelectControllers(CpuContext* ctx) {
    ClassicCoop::SetUpSelect(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x806850F8, ClassicCoop_SelectControllers, "ClassicCoop_SelectControllers");

extern "C" void ClassicCoop_SelectPanel(CpuContext* ctx) {
    ClassicCoop::CreatePanel(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80685684, ClassicCoop_SelectPanel, "ClassicCoop_SelectPanel");

extern "C" void ClassicCoop_SelectSave(CpuContext* ctx) {
    func_806846E0(ctx);
    ClassicCoop::ReadSelect();
}
REGISTER_NATIVE_FUNCTION_AS(0x806846E0, ClassicCoop_SelectSave, "ClassicCoop_SelectSave");

extern "C" void ClassicCoop_SetupStage(CpuContext* ctx) {
    const CpuContext saved = *ctx;
    ClassicCoop::ClearExtraSlots(ctx);
    *ctx = saved;
    func_806E0BC8(ctx);
    const uint32_t result = ctx->gpr[3];
    ClassicCoop::AddPartner(ctx);
    ctx->gpr[3] = result;
}
REGISTER_NATIVE_FUNCTION_AS(0x806E0BC8, ClassicCoop_SetupStage, "ClassicCoop_SetupStage");

extern "C" void ClassicCoop_SetupBoss(CpuContext* ctx) {
    const CpuContext saved = *ctx;
    ClassicCoop::ClearExtraSlots(ctx);
    *ctx = saved;
    func_806E15F4(ctx);
    const uint32_t result = ctx->gpr[3];
    ClassicCoop::AddBossPartner(ctx);
    ctx->gpr[3] = result;
}
REGISTER_NATIVE_FUNCTION_AS(0x806E15F4, ClassicCoop_SetupBoss, "ClassicCoop_SetupBoss");

extern "C" void ClassicCoop_Continue(CpuContext* ctx) {
    func_806E13F4(ctx);
    ClassicCoop::RestoreAfterContinue();
}
REGISTER_NATIVE_FUNCTION_AS(0x806E13F4, ClassicCoop_Continue, "ClassicCoop_Continue");

extern "C" void ClassicCoop_CreateSlot(CpuContext* ctx) {
    ClassicCoop::PrepareExtraSlot(ctx);
    func_8082C050(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8082C050, ClassicCoop_CreateSlot, "ClassicCoop_CreateSlot");

extern "C" void ClassicCoop_MatchRule(CpuContext* ctx) {
    func_809536A4(ctx);  // returns the object in r3
    ClassicCoop::TrackFifthPlayer(ctx->gpr[3]);
}
REGISTER_NATIVE_FUNCTION_AS(0x809536A4, ClassicCoop_MatchRule, "ClassicCoop_MatchRule");

extern "C" void ClassicCoop_PlayerLoaders(CpuContext* ctx) {
    ClassicCoop::PrepareLoaders(ctx);
    func_80944F1C(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80944F1C, ClassicCoop_PlayerLoaders, "ClassicCoop_PlayerLoaders");

extern "C" void ClassicCoop_PlayerLoaderUpdate(CpuContext* ctx) {
    ClassicCoop::UpdateLoader(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80946004, ClassicCoop_PlayerLoaderUpdate, "ClassicCoop_PlayerLoaderUpdate");

extern "C" void ClassicCoop_CpuInput(CpuContext* ctx) {
    const uint32_t ai = ctx->gpr[3];
    func_808FE2F8(ctx);
    ClassicCoop::DrivePartner(ai);
}
REGISTER_NATIVE_FUNCTION_AS(0x808FE2F8, ClassicCoop_CpuInput, "ClassicCoop_CpuInput");

extern "C" void ClassicCoop_PlayerPanel(CpuContext* ctx) {
    const uint32_t ifPlayer = ctx->gpr[3];
    const uint32_t parameters = ctx->gpr[4];
    func_800E08A0(ctx);
    ClassicCoop::ColorPanel(ctx, ifPlayer, parameters);
}
REGISTER_NATIVE_FUNCTION_AS(0x800E08A0, ClassicCoop_PlayerPanel, "ClassicCoop_PlayerPanel");

extern "C" void ClassicCoop_AssignCopyPool(CpuContext* ctx) {
    ClassicCoop::AssignCopyPool(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x808299AC, ClassicCoop_AssignCopyPool, "ClassicCoop_AssignCopyPool");

extern "C" void ClassicCoop_LoadCopy(CpuContext* ctx) {
    ClassicCoop::LoadCopy(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8082A0AC, ClassicCoop_LoadCopy, "ClassicCoop_LoadCopy");

extern "C" void ClassicCoop_UpdateRebirth(CpuContext* ctx) {
    ClassicCoop::UpdateRebirth(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80950184, ClassicCoop_UpdateRebirth, "ClassicCoop_UpdateRebirth");
