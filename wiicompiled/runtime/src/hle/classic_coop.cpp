// Classic Mode 2-player co-op (vanilla RSBE01 rev 1), the partner in slot 2 on every stage but Break the
// Targets, including team stages and Stage 11 with five fighters on screen and the final boss.
//
// The translated original of every hooked function always runs as well:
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
//   ftSlotManager's createSlot (sora_melee 0x8082C050): gives the fighter without memory of its own an extra heap.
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
extern "C" void func_800E20CC(CpuContext* ctx);  // IfPlayer panel color(this, color, parameter)
extern "C" void func_8082C050(CpuContext* ctx);  // ftSlotManager::createSlot(kind, costume, _, slot), translated
extern "C" void func_800AF8D0(CpuContext* ctx);  // number of colors of (muSelchkind)
extern "C" void func_800AF708(CpuContext* ctx);  // gmCharacterKind -> muSelchkind
extern "C" void func_800AF93C(CpuContext* ctx);  // color file number of (muSelchkind, color)
extern "C" void func_800259A4(CpuContext* ctx);  // gfMemoryPool::create(memory, size, name)
extern "C" void func_800262FC(CpuContext* ctx);  // sets up a pool's allocator (pool, heap type, 0)
extern "C" void func_80024458(CpuContext* ctx);  // registers (heap type, pool) with gfHeapManager

namespace ClassicCoop {

constexpr uint32_t kGameGlobalPointer = 0x805A00E0u;
constexpr uint32_t kGlobalModeMelee = 0x08u;
constexpr uint32_t kGlobalCorps = 0x3Cu;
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
constexpr uint32_t kHeapSize = 0x00700000u;
constexpr uint32_t kHeapName = kHeapAddress + kHeapSize;
constexpr uint32_t kHeapType = 0x3Bu;            // unused by the vanilla game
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
static void Remember(CpuContext* ctx, uint8_t* mode, const Config& config, const Plan& plan, bool boss) {
    const int partnerSlot = boss ? kBossPartnerSlot : kPartnerSlot;
    const uint32_t selectKind = Call(ctx, func_800AF708, static_cast<uint32_t>(plan.fighter));
    const int colors = selectKind == 0x28 ? 0 : static_cast<int>(Call(ctx, func_800AF8D0, selectKind));
    const int color = PickColor(mode, plan.fighter, colors, partnerSlot);
    const uint32_t colorFile = selectKind == 0x28 ? 0 : Call(ctx, func_800AF93C, selectKind, color);
    uint8_t* partner = Slot(mode, partnerSlot);
    partner[kColor] = static_cast<uint8_t>(color);
    partner[kColorFile] = static_cast<uint8_t>(colorFile);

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

    const Config config = LoadConfig();
    const Plan plan = MakePlan(mode, corps, config);
    if (plan.verdict != Verdict::Join) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no partner on this stage: %s\n", Reason(plan.verdict));
        return;
    }
    Join(mode, corps, config, plan, [&](int index) { ResetSlot(ctx, modeAddress, index); });
    if (plan.fighter != config.fighter) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: fighter 0x%02X cannot join this stage, the partner plays 0x%02X\n",
                config.fighter, plan.fighter);
    }
    Remember(ctx, mode, config, plan, false);
}

static void AddBossPartner(CpuContext* ctx) {
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);

    const Config config = LoadConfig();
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
static bool EnsureHeap(CpuContext* ctx) {
    const uint32_t entry = kHeapTable + kHeapType * 16u;
    if (!Memory::Contains(entry, 16) || !Memory::Contains(kHeapAddress, kHeapSize + 16)) return false;
    const uint32_t pool = Memory::Read32(entry + 4);
    if (pool == kHeapAddress) return true;
    if (pool != 0) return false;
    std::memcpy(Memory::GetPointer(kHeapName, 12), "ClassicCoop", 12);
    Call(ctx, func_800259A4, kHeapAddress, kHeapSize, kHeapName);
    Memory::Write8(kHeapAddress + 0x24u, 1);  // as gfHeapManager::createHeap does
    Call(ctx, func_80024458, kHeapType, kHeapAddress);
    Call(ctx, func_800262FC, kHeapAddress, kHeapType, 0);
    RT_LOGF(RT_TAG_HLE, "classic co-op: extra fighter heap: %u bytes at 0x%08X\n", kHeapSize, kHeapAddress);
    return true;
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
    // nobody uses when this fighter needs them (ChooseFighter on a stage; a hand is not a fighter).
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

}  // namespace ClassicCoop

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
