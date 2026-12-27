// Classic Mode 2-player co-op (vanilla RSBE01 rev 1), the partner in slot 2 on every stage but Break the
// Targets, including team stages and Stage 11 with five fighters on screen and the final boss.
//
// Choosing the partner (character select screen, sora_menu_sel_char): Classic Mode's screen gets a second panel. With a
// controller on port 2 it is player 2's; without one it is a CPU ally panel like Training's, which player 1 sets up
// (Lv. 1-9). The first time it is closed (N/A): with no one in it Classic Mode stays the one-player mode. Its top
// button (Human / CPU / N/A) works as in VS Mode, and what was chosen is kept for the whole session. A second
// player who plugs in a controller and presses Start joins as the human. classic_coop.ini only switches the feature off.
//
// The translated original of every hooked function always runs as well:
//   The screen's controller setup (0x806850F8): asks for two panels and finds the second controller.
//   The screen's panel creation (0x80685684): makes the second panel a CPU one (default token) when nothing is remembered or there is no second controller.
//   The screen's click (0x8068B100) and Start check (0x8068D144): player 1's own top button stays locked, and Start
//     on the second controller makes that player panel 2's human.
//   gfSceneManager::process (0x8002D1A0): every two seconds outside a match, the loaded Solo menu text for Classic Mode
//     is changed to the same-length line "... That's simple. (1-2 players)" (8-bit and 16-bit copies; nothing on the disc).
//   Panel button (0x80697B08): panel 2's top button (Human / CPU / N/A) answers as in VS Mode.
//   Panel 2 starts as a CPU with the screen's default token (as in Training); a token left there is saved as no partner.
//   Stage::processAnim (sora_melee 0x8092CC9C): raises the stage camera's farthest distance while a partner plays (human or CPU).
//   The screen's save on leaving (0x806846E0): reads what was chosen on the second panel.
//   sqSingleSimple's stage fighter setup (sora_scene 0x806E0BC8): writes the partner into the match's player slots
//     (classic_coop_rules.h). Settings: classic_coop.ini next to the executable, read again for every stage.
//   sqSingleSimple's Continue (sora_scene 0x806E13F4): full lives again, and the partner back on a team stage.
//   The match-end results (sora_melee 0x80955808): the partner's lives left, carried to the next stage like player 1's.
//   sqSingleSimple's final boss setup (sora_scene 0x806E15F4): puts the partner in player slot 4 (slots 2 and 3
//     are where the game reads Master Hand and Crazy Hand).
//   The match rule's constructor (sora_melee 0x809536a4): makes it track a fifth player (win check, KO refills).
//   The player loader mask (sora_melee 0x80944F1C): asks for the loader the game leaves out (player 5 on a stage,
//     player 4 against the hands), without which that fighter is never loaded.
//   The player loader update (sora_melee 0x80946004): lets player 4's loader start in the boss scene.
//   aiInput::update (sora_melee 0x808FE2F8): a CPU partner's controls on the final boss only - defence against the
//     hands (shield timed to the hit, dodges) and the attack on them (Olimar plucks and throws Pikmin). On other
//     stages the partner is the game's own CPU.
//   A hitbox put out, and the attack module's destructor (sora_melee 0x80744908, 0x8074437C): which projectiles and
//     others have hitboxes, for that defence.
//   IfPlayer's setup (main.dol 0x800E08A0): the damage panel colors.
//   The boss stage's rebirth operator (sora_melee 0x80950184): the partner's KOs don't use up player 1's reserve of
//     lives, so only player 1 running out ends the fight. Shared stocks: whoever loses the last life takes one from
//     the other if that one has two or more.
//   ftManager::setDead (sora_melee 0x80816018): the same sharing on every other stage, as the KO takes the life.
//   The share-stock update (sora_melee 0x809583EC): the Team VS routine that gives a player out of lives one of a
//     teammate's when Start is pressed, switched on for Classic Mode (it is off for every mode but a few VS ones).
//   The match-end results (0x80955808) also give player 1 one life when the stage ends with none (the partner won it).
//   New hooks need a full translation (build without -SkipTranslate): the translated callers only reach a native
//     function the translator has been told about.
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
#include <functional>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

#include "abi_bridge.h"
#include "hle/classic_coop_rules.h"
#include "memory.h"
#include "netplay_session.h"
#include "runtime_config.h"
#include "runtime_log.h"

extern "C" void func_806E0BC8(CpuContext* ctx);  // sqSingleSimple: stage fighter setup, translated
extern "C" void func_8004FF3C(CpuContext* ctx);  // gmPlayerInitData default(slot, index)
extern "C" void func_806E13F4(CpuContext* ctx);  // sqSingleSimple: Continue, translated
extern "C" void func_80955808(CpuContext* ctx);  // the match rule: writes the match-end results, translated
extern "C" void func_806E15F4(CpuContext* ctx);  // sqSingleSimple: final boss setup, translated
extern "C" void func_809536A4(CpuContext* ctx);  // the match rule's constructor (this, _), translated
extern "C" void func_80944F1C(CpuContext* ctx);  // sets which player loaders exist (manager, mask*), translated
extern "C" void func_808FE2F8(CpuContext* ctx);  // aiInput::update(this), a CPU fighter's controller, translated
extern "C" void func_80744908(CpuContext* ctx);  // soCollisionAttackModuleImpl: a hitbox is put out, translated
extern "C" void func_8074437C(CpuContext* ctx);  // soCollisionAttackModuleImpl's destructor, translated
extern "C" void func_80815C40(CpuContext* ctx);  // ftManager::getEntryId(this, player number), translated
extern "C" void func_80814F20(CpuContext* ctx);  // ftManager::getFighter(this, entry id, -1: the current one)
extern "C" void func_80946004(CpuContext* ctx);  // player loader update(loader), translated
extern "C" void func_800E08A0(CpuContext* ctx);  // IfPlayer setup(this, parameters), translated
extern "C" void func_808299AC(CpuContext* ctx);  // Kirby's slot takes a copy pool for another slot
extern "C" void func_8082A0AC(CpuContext* ctx);  // loads Kirby's copy files for another slot
extern "C" void func_800E20CC(CpuContext* ctx);  // IfPlayer panel color(this, color, parameter)
extern "C" void func_8082C050(CpuContext* ctx);  // ftSlotManager::createSlot(kind, costume, _, slot), translated
extern "C" void func_800AF8D0(CpuContext* ctx);  // number of colors of (muSelchkind)
extern "C" void func_800AF708(CpuContext* ctx);  // gmCharacterKind -> muSelchkind
extern "C" void func_800AF93C(CpuContext* ctx);  // color file number of (muSelchkind, color)
extern "C" void func_8092CC9C(CpuContext* ctx);  // Stage::processAnim(this), translated
extern "C" void func_8068B100(CpuContext* ctx);  // character select: a pad's click (task, panel, pad status), translated
extern "C" void func_8068D144(CpuContext* ctx);  // character select: the Start button check (task), translated
extern "C" void func_8069DB68(CpuContext* ctx);  // character select: which button a hand points at (hand, &panel, 0)
extern "C" void func_8068BE7C(CpuContext* ctx);  // character select: sets a panel's kind (task, panel, kind)
extern "C" void func_8069ECAC(CpuContext* ctx);  // character select: coin picked up / put down (coin, hand)
extern "C" void func_8069C838(CpuContext* ctx);  // character select: hand refresh (hand)
extern "C" void func_8002D1A0(CpuContext* ctx);  // gfSceneManager::process(this), once per frame, translated
extern "C" void func_80697B08(CpuContext* ctx);  // character select: which button of a panel is at a point (area, rect, pos, panel)
extern "C" void func_806903C8(CpuContext* ctx);  // character select: where a token goes in the tray (task, &position, state)
extern "C" void func_8069E4B8(CpuContext* ctx);  // character select: moves a coin to a position (coin, &position)
extern "C" void func_8068AF60(CpuContext* ctx);  // character select: the tray takes a panel (task, panel, state)
extern "C" void func_8069186C(CpuContext* ctx);  // character select: shows or hides the "ready to fight" banner (task, show)
extern "C" void func_80691C08(CpuContext* ctx);  // character select: the banner's press animation (task)
extern "C" void func_80696544(CpuContext* ctx);  // character select: a panel is decided (area)
extern "C" void func_80687318(CpuContext* ctx);  // character select: leaves the screen (task, 1, panel, 0)
extern "C" void func_800742B0(CpuContext* ctx);  // sndSystem::playSE(system, id, -1, 0, 0, -1)
extern "C" void func_80696F60(CpuContext* ctx);  // character select: a panel's state (area, state)
extern "C" void func_806850F8(CpuContext* ctx);  // character select: which controller each panel has, translated
extern "C" void func_80685684(CpuContext* ctx);  // character select: creates a panel (task, index, ...), translated
extern "C" void func_806846E0(CpuContext* ctx);  // character select: saves the panels' choices (task), translated
extern "C" void func_8002AE48(CpuContext* ctx);  // gfPadSystem::getSysPadStatus(this, port, status)
extern "C" void func_809583EC(CpuContext* ctx);  // the share-stock update (this), translated
extern "C" void func_80816018(CpuContext* ctx);  // ftManager::setDead(this, entry id, ...), translated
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
constexpr uint32_t kSelTaskBanner = 0x5E8u;      // the "ready to fight" banner is shown
constexpr uint32_t kSelTaskLeaving = 0x64Cu;     // -1 while the screen is open, else it is being left
constexpr uint32_t kSoundSystemPointer = 0x805A01D0u;
constexpr uint32_t kAreaList = 0x44u;         // the task's pointers to its panels' areas
constexpr uint32_t kAreaBytes = 0x200u;
constexpr uint32_t kAreaHand = 0x1A8u;        // the panel's hand (cursor)
constexpr uint32_t kAreaCoin = 0x1ACu;        // the panel's coin (token)
constexpr uint32_t kAreaTask = 0x1F4u;
constexpr uint32_t kAreaKind = 0x1B4u;        // 0 N/A, 1 human, 2 CPU
constexpr uint32_t kTrayState = 0x29u;         // a CPU's token waits in the tray
constexpr uint32_t kAreaState = 0x1B8u;       // kNoSelectKind: no fighter yet
constexpr uint32_t kAreaController = 0x1DCu;  // -1: none
constexpr uint32_t kCoinHolder = 0x10u;
constexpr uint32_t kHandBytes = 0xD0u;
constexpr uint32_t kHandCoin = 0xA0u;
constexpr uint32_t kHandFrame = 0xCCu;
constexpr uint32_t kHandFrameFree = 0x806A086Cu;
constexpr uint32_t kHandFrameHolding = 0x806A07F8u;  // floats the screen sets on a hand that takes / lets go of a coin
constexpr uint32_t kButtonKind = 0x1Du;       // a panel's top button: Human, CPU, N/A
constexpr int kKindNone = 0;
constexpr int kKindHuman = 1;
constexpr int kKindCpu = 2;
constexpr uint32_t kPadSystemPointer = 0x805A0040u;
constexpr uint32_t kPadPressed = 0x0Cu;          // in gfPadStatus: buttons that went down this frame
constexpr uint32_t kPadStart = 0x1000u;
constexpr uint32_t kPadA = 0x100u;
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
// A fighter, weapon, item or enemy: its module accesser (+0x60), the module list (+0xD8), and in it the modules
constexpr uint32_t kObjectAccesser = 0x60u;
constexpr uint32_t kAccesserModules = 0xD8u;
constexpr uint32_t kModuleMotion = 0x08u;
constexpr uint32_t kModulePosture = 0x0Cu;
constexpr uint32_t kModuleSituation = 0x14u;  // getKind (+0x14): 0 on the ground
constexpr uint32_t kModuleTeam = 0x18u;
constexpr uint32_t kModuleAttack = 0x1Cu;
constexpr uint32_t kModuleStatus = 0x70u;     // soStatusModule: getStatusKind is virtual +0x48
constexpr uint32_t kModuleListBytes = 0x90u;
constexpr uint32_t kAttackVtable = 0x80AE2630u;  // soCollisionAttackModuleImpl
constexpr uint32_t kAttackAccesser = 0x28u;
constexpr uint32_t kAttackParts = 0x30u;         // soArray of parts: +0 state (0 off), +8 offset, +0x14 size
constexpr uint32_t kFtManagerPointer = 0x80B87C28u;
// Olimar: his three lists of Pikmin, and those lists' vtable
constexpr uint8_t kOlimar = 0x1Au;
constexpr uint32_t kPikminLists = 0x1FD08u;
constexpr uint32_t kPikminListBytes = 0x80u;
constexpr uint32_t kPikminListVtable = 0x80B19960u;

constexpr uint32_t kRulePlayerCount = 0x104u;  // stOperatorRuleMelee: how many players it keeps track of

// The extra fighter heap: MEM2 above the game's arena (ends 0x94000000) and above the translated modules' homes
// (projects/brawl/module_layout.json ends 0x94BA1FE0), inside the 128 MB the runtime maps. The console has nothing
// there, so no game allocation can land in it.
constexpr uint32_t kHeapAddress = 0x94C00000u;
constexpr uint32_t kHeapRegionSize = 0x00900000u;  // the extra heap, then Kirby's extra copy pool
constexpr uint32_t kKirbyPoolSize = 0x000B4000u;   // one of Kirby's copy pools (0x99000) plus its small file's share
// Most fighters need 0x62D000 at most. Pokemon Trainer needs more: when the Pokemon changes, the next one's costume and
// motion files can be 600 KB larger than the last one's, and have to fit where those were.
constexpr uint32_t kHeapSize = kHeapRegionSize - kKirbyPoolSize;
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
static bool g_borrowedByKo = false;  // SetDead gave a life for the KO in progress (the rebirth update must not as well)
static bool g_playerOut = false;     // at the last update of the match, player 1 had no lives and the partner had some
static int g_lastOwnLeft = -2, g_lastPartnerLeft = -2;
static void ApplySafetyStock(uint8_t* mode);
static int g_partnerStocks = 0;            // the partner's lives in this run; 0: a new run, as many as player 1
static int g_partnerHudColor = kHudBlue;
static uint32_t g_addedLoaders = 0;
static CssPick g_pick;              // from the last Classic Mode character select screen
static bool g_twoPanels = false;    // that screen has our second panel
static bool g_cpuPanel = false;     // and it is a CPU one
static bool g_defaultToken = false; // and it started as a CPU with the screen's own default token (nothing remembered)
static uint32_t g_defaultState = 0; // the state that token was created in (its fighter, or the random tile)
// Everything the two devices must agree on is counted in game frames: a wall clock differs between them.
static uint32_t g_frames = 0;       // scene frames since the game started (gfSceneManager::process)
static uint32_t g_badgeSeen = 0;    // the frame the pointer was last on panel 2's top button (0: never)
constexpr uint32_t kBadgeFrames = 24;
static bool g_openHuman = false;    // online: panel 2 opens as a human on the second controller, once it can
static bool g_wasOnline = false;
static uint32_t g_lastNetFrame = 0;
static bool g_gameBanner = false;   // the game's own check is ready (it shows the banner and handles Start)
static uint32_t g_bannerSound = 0;     // the frame the banner's sound last played
constexpr uint32_t kBannerSoundFrames = 90;
static bool g_bannerOurs = false;   // the banner was shown by ReadyOverride
static bool g_unplaced = false;     // the panel was saved without a fighter

// The heaps a fighter slot had before it was moved to ours.
struct SlotHeaps {
    bool saved = false;
    uint32_t instance = 0;
    uint32_t resource = 0;
    uint32_t sub[4] = {};
};
static SlotHeaps g_slotHeaps[kSlotCount];

// Online, both devices use the built-in settings: classic_coop.ini is a file of this device alone.
static Config LoadConfig() {
    if (NetplaySession::Active()) return Config{};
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
    case Verdict::SlotTaken: return "a slot after player 1 is taken";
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
static uint32_t g_mashFrame = 0;  // frames the partner has mashed so far
static bool g_mashing = false;
static int g_cpuLevel = 9;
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

// ---- What the partner sees of danger ---------------------------------------------------------------------------

// Someone that can hurt the partner, followed from frame to frame by its module list.
struct Tracked {
    uint32_t modules = 0;
    uint32_t seen = 0;       // the last frame it was looked at
    uint32_t motion = 0;
    uint32_t since = 0;      // when that motion began
    bool struck = false;     // it has put out a hitbox during it
    Point position{};
};
constexpr int kTracked = 32;
static Tracked g_tracked[kTracked];
constexpr int kAttackers = 96;
static uint32_t g_attackers[kAttackers];  // attack modules that have put a hitbox out: projectiles are found here
static OnsetTable g_onsets;
static Defender g_defender;
static PluckState g_pluck;
static int g_pluckLogs = 0;
static uint32_t g_frame = 0;
static Point g_lastSelf{};
static uint32_t g_lastSelfFrame = 0;
static int g_defences = 0;

static void ForgetSenses() {
    for (Tracked& tracked : g_tracked) tracked = Tracked{};
    for (uint32_t& attacker : g_attackers) attacker = 0;
    g_defender = Defender{};
    g_pluck = PluckState{};
    g_pluckLogs = 0;
    g_defences = 0;
    g_frame = 0;
    g_lastSelf = Point{};
    g_lastSelfFrame = 0;
    g_bossFrame = 0;
    g_mashFrame = 0;
    g_mashing = false;
}

static void NoteAttacker(uint32_t module) {
    if (!g_match.active || !g_match.boss) return;
    int empty = -1;
    for (int i = 0; i < kAttackers; ++i) {
        if (g_attackers[i] == module) return;
        if (empty < 0 && g_attackers[i] == 0) empty = i;
    }
    if (empty >= 0) g_attackers[empty] = module;
}

static void ForgetAttacker(uint32_t module) {
    for (uint32_t& attacker : g_attackers) {
        if (attacker == module) attacker = 0;
    }
}

// Calls the guest's virtual function at `entry` of `object`'s vtable.
static uint32_t CallVirtual(CpuContext* ctx, uint32_t object, uint32_t entry, uint32_t r4 = 0) {
    if (object == 0) return 0;
    const uint32_t table = ReadPointer(object, entry + 4);
    const uint32_t target = table != 0 ? Memory::Read32(table + entry) : 0;
    if (target == 0) return 0;
    ctx->gpr[3] = object;
    ctx->gpr[4] = r4;
    InvokeIndirectCpu(target, ctx);
    return ctx->gpr[3];
}

static uint32_t ModulesOf(uint32_t accesser) {
    return accesser != 0 && Memory::Contains(accesser, kAccesserModules + 4)
               ? ReadPointer(accesser + kAccesserModules, kModuleListBytes)
               : 0;
}

static uint32_t ModulesOfObject(uint32_t object) {
    return object != 0 && Memory::Contains(object, kObjectAccesser + 4)
               ? ModulesOf(Memory::Read32(object + kObjectAccesser))
               : 0;
}

static bool PositionOf(uint32_t modules, Point& position) {
    const uint32_t posture = ReadPointer(modules + kModulePosture, 0x18u);
    if (posture == 0) return false;
    position = {ReadFloat(posture + 0x0Cu), ReadFloat(posture + 0x10u)};
    return std::isfinite(position.x) && std::isfinite(position.y);
}

static int TeamOf(CpuContext* ctx, uint32_t modules) {
    const uint32_t team = CallVirtual(ctx, ReadPointer(modules + kModuleTeam, 4), 0x10u);
    return team != 0 ? static_cast<int>(CallVirtual(ctx, team, 0x10u)) : -1;
}

// How far the active hitboxes reach from their owner, or -1 with none out.
static float HitboxReach(CpuContext* ctx, uint32_t attack) {
    if (attack == 0 || !Memory::Contains(attack, kAttackParts + 4) || Memory::Read32(attack) != kAttackVtable) return -1;
    const uint32_t parts = ReadPointer(attack + kAttackParts, 4);
    const uint32_t count = CallVirtual(ctx, parts, 0x14u);
    float reach = -1;
    for (uint32_t i = 0; i < count && i < 24u; ++i) {
        const uint32_t part = CallVirtual(ctx, parts, 0x0Cu, i);
        if (part == 0 || !Memory::Contains(part, 0x18u) || Memory::Read32(part) == 0) continue;
        const float x = ReadFloat(part + 0x08u);
        const float y = ReadFloat(part + 0x0Cu);
        const float z = ReadFloat(part + 0x10u);
        // The offset is from a bone, so only roughly how far out the hit is.
        const float size = ReadFloat(part + 0x14u) + std::min(std::sqrt(x * x + y * y + z * z), 10.0f);
        if (std::isfinite(size)) reach = std::max(reach, std::min(size, 40.0f));
    }
    return reach;
}

// The partner and what it knows this frame.
struct Senses {
    Point self{};
    Point velocity{};
    int team = -1;
    bool grounded = true;
    uint32_t fighter = 0;
};

// Looks at one possible attacker and keeps the most urgent danger in `threat`. `kind` names a fighter or an enemy
// for learning its moves (0: a weapon or an item, whose hitbox just travels); `hand` for Master and Crazy Hand.
static void Watch(CpuContext* ctx, const Senses& senses, uint32_t modules, uint32_t kind, bool hand, Threat& threat) {
    Point position;
    if (modules == 0 || !PositionOf(modules, position)) return;
    Tracked* tracked = nullptr;
    Tracked* oldest = &g_tracked[0];
    for (Tracked& entry : g_tracked) {
        if (entry.modules == modules) {
            tracked = &entry;
            break;
        }
        if (entry.seen < oldest->seen) oldest = &entry;
    }
    if (tracked == nullptr) {
        tracked = oldest;
        *tracked = Tracked{};
        tracked->modules = modules;
    }
    if (tracked->seen == g_frame) return;  // already looked at this frame
    const bool followed = tracked->seen + 1 == g_frame;
    Point velocity{};
    if (followed) velocity = {position.x - tracked->position.x, position.y - tracked->position.y};
    if (std::fabs(velocity.x) > 15.0f || std::fabs(velocity.y) > 15.0f) velocity = {};  // it was moved, not flying
    const uint32_t motion = kind != 0 ? CallVirtual(ctx, ReadPointer(modules + kModuleMotion, 4), 0x5Cu) : 0;
    if (!followed || motion != tracked->motion) {
        tracked->motion = motion;
        tracked->since = g_frame;
        tracked->struck = false;
    }
    tracked->position = position;
    tracked->seen = g_frame;

    const uint32_t key = kind != 0 ? (kind << 20) ^ (motion & 0xFFFFFu) : 0;
    const int elapsed = static_cast<int>(g_frame - tracked->since);
    const float reach = HitboxReach(ctx, ReadPointer(modules + kModuleAttack, kAttackParts + 4));
    const Point relative{velocity.x - senses.velocity.x, velocity.y - senses.velocity.y};
    const float dx = position.x - senses.self.x;
    const float dy = position.y - senses.self.y;
    const float distance = std::sqrt(dx * dx + dy * dy);

    float frames = -1;
    bool hitbox = true;
    if (reach >= 0) {
        if (!tracked->struck && followed) g_onsets.Learn(key, elapsed);
        tracked->struck = true;
        frames = FramesToContact(senses.self, position, relative, reach);
    } else {
        const int onset = tracked->struck ? -1 : g_onsets.Find(key);
        if (onset >= 0 && elapsed <= onset && distance < (hand ? 45.0f : 28.0f)) {
            frames = static_cast<float>(onset - elapsed);
        }
        if (hand && distance < 55.0f && velocity.x * velocity.x + velocity.y * velocity.y > 1.5f) {
            const float lunge = FramesToContact(senses.self, position, velocity, 12.0f);
            if (lunge >= 0 && (frames < 0 || lunge < frames)) {
                frames = lunge;
                hitbox = false;
            }
        }
    }
    if (frames >= 0 && (threat.frames < 0 || frames < threat.frames)) threat = {frames, hitbox, position.x};
}

static uint32_t FighterOf(CpuContext* ctx, int player) {
    const uint32_t manager = ReadPointer(kFtManagerPointer, 0x158u);
    if (manager == 0) return 0;
    ctx->gpr[3] = manager;
    ctx->gpr[4] = static_cast<uint32_t>(player);
    func_80815C40(ctx);
    const uint32_t entry = ctx->gpr[3];
    if (entry == 0xFFFFFFFFu) return 0;
    ctx->gpr[3] = manager;
    ctx->gpr[4] = entry;
    ctx->gpr[5] = 0xFFFFFFFFu;
    func_80814F20(ctx);
    const uint32_t fighter = ctx->gpr[3];
    return fighter != 0 && Memory::Contains(fighter, kObjectAccesser + 4) ? fighter : 0;
}

// Calls `use(enemy, kind)` for every Master Hand and Crazy Hand.
template <typename Use>
static void ForEachHand(Use&& use) {
    const uint32_t manager = ReadPointer(kEnemyManagerPointer, 8);
    if (manager == 0) return;
    const uint32_t count = Memory::Read32(manager);
    if (count > 256) return;
    const uint32_t entries = ReadPointer(manager + 4, count * kEnemyEntrySize);
    if (entries == 0) return;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t entry = entries + i * kEnemyEntrySize;
        if (*Memory::GetPointer(entry, 1) == 0) continue;
        const uint32_t enemy = ReadPointer(entry + 0x14u, kEnemyKind + 4);
        if (enemy == 0) continue;
        const uint32_t kind = Memory::Read32(enemy + kEnemyKind);
        if (kind == kEnemyMasterHand || kind == kEnemyCrazyHand) use(enemy, kind);
    }
}

// The most urgent danger on the final boss: the hands, and whatever else of theirs has a hitbox out.
static Threat LookForDanger(CpuContext* ctx, const Senses& senses) {
    Threat threat;
    uint32_t friends[kSlotCount] = {};
    int friendCount = 0;
    for (int i = 0; i < kSlotCount; ++i) {
        const uint32_t modules = ModulesOfObject(FighterOf(ctx, i));
        if (modules != 0) friends[friendCount++] = modules;  // only players are fighters here
    }
    ForEachHand([&](uint32_t enemy, uint32_t kind) {
        Watch(ctx, senses, ModulesOfObject(enemy), 0x100u + kind, true, threat);
    });
    for (uint32_t& attacker : g_attackers) {
        if (attacker == 0) continue;
        if (!Memory::Contains(attacker, kAttackParts + 4) || Memory::Read32(attacker) != kAttackVtable) {
            attacker = 0;
            continue;
        }
        const uint32_t modules = ModulesOf(Memory::Read32(attacker + kAttackAccesser));
        if (modules == 0 || Memory::Read32(modules + kModuleAttack) != attacker) continue;
        bool ours = false;
        for (int i = 0; i < friendCount; ++i) ours = ours || friends[i] == modules;
        if (ours || HitboxReach(ctx, attacker) < 0 || TeamOf(ctx, modules) == senses.team) continue;
        Watch(ctx, senses, modules, 0, false, threat);  // does nothing for one already watched
    }
    return threat;
}

static void WriteController(uint32_t ai, const PadState& pad) {
    WriteFloat(ai + kAiStickX, pad.x);
    WriteFloat(ai + kAiStickY, pad.y);
    WriteFloat(ai + kAiSubStickX, 0.0f);
    WriteFloat(ai + kAiSubStickY, 0.0f);
    Memory::Write32(ai + kAiButtons, (Memory::Read32(ai + kAiButtons) & 0x8000u) | pad.buttons);
}

// The partner's fighter status ID (0xFFFFFFFF when it has no fighter).
static uint32_t PartnerStatus(CpuContext* ctx) {
    const uint32_t modules = ModulesOfObject(FighterOf(ctx, g_match.partnerSlot));
    if (modules == 0) return 0xFFFFFFFFu;
    const uint32_t status = ReadPointer(modules + kModuleStatus, 4);
    return status != 0 ? CallVirtual(ctx, status, 0x48u) : 0xFFFFFFFFu;
}

// Held by a fighter or a hand: mashes the way a person does, at the pace of the CPU level. True when it did.
static bool EscapeGrab(CpuContext* ctx, uint32_t ai) {
    const uint32_t status = PartnerStatus(ctx);
    if (!IsGrabStatus(status)) {
        g_mashing = false;
        return false;
    }
    static uint32_t lines = 0;
    if (!g_mashing) {
        g_mashing = true;
        g_mashFrame = 0;
        if (++lines <= 40) {
            RT_LOGF(RT_TAG_HLE, "classic co-op: partner held (status 0x%02X), mashing every %u frames\n", status,
                    MashPeriod(g_cpuLevel));
        }
    }
    WriteController(ai, MashPad(g_mashFrame++, g_cpuLevel));
    return true;
}

// After the game's CPU has set its controls for the frame: on the final boss, which that CPU cannot fight, defend
// against the hands and attack them. On every other stage the game's controls stand. A second controller's input is
// never touched.
static void DrivePartner(CpuContext* ctx, uint32_t ai) {
    if (!g_match.active || !Memory::Contains(ai, kAiInputBytes)) return;
    if (*Memory::GetPointer(ai + kAiPlayer, 1) != g_match.partnerSlot) return;
    if ((*Memory::GetPointer(ai + kAiFlags, 1) & 0x80) == 0) return;  // not a CPU
    const uint8_t* mode = OurMatch();
    if (mode == nullptr || Slot(mode, g_match.partnerSlot)[kState] != kStateCpu) return;
    if (EscapeGrab(ctx, ai)) return;
    if (!g_match.boss) return;
    const int level = g_cpuLevel;

    const uint32_t manager = ReadPointer(kAiManagerPointer, 0x388u);
    const uint32_t records = manager ? ReadPointer(manager + kAiRecords, 14u * kAiRecordSize) : 0;
    if (records == 0) return;
    const uint32_t record = records + static_cast<uint32_t>(g_match.partnerSlot) * kAiRecordSize;
    Senses senses;
    senses.self = {ReadFloat(record + kAiRecordPosition), ReadFloat(record + kAiRecordPosition + 4)};

    ++g_frame;
    if (g_lastSelfFrame + 1 == g_frame) {
        senses.velocity = {senses.self.x - g_lastSelf.x, senses.self.y - g_lastSelf.y};
        if (std::fabs(senses.velocity.x) > 15.0f || std::fabs(senses.velocity.y) > 15.0f) senses.velocity = {};
    }
    g_lastSelf = senses.self;
    g_lastSelfFrame = g_frame;

    senses.fighter = FighterOf(ctx, g_match.partnerSlot);
    const uint32_t modules = ModulesOfObject(senses.fighter);
    Threat threat;
    if (modules != 0) {
        senses.team = TeamOf(ctx, modules);
        senses.grounded = CallVirtual(ctx, ReadPointer(modules + kModuleSituation, 4), 0x14u) == 0;
        threat = LookForDanger(ctx, senses);
    }
    const uint32_t random = (g_frame * 2654435761u) >> 7;
    PadState pad = Defend(g_defender, threat, senses.self, level, senses.grounded, random);
    if (pad.drive) {
        if (g_defender.age == 1 && ++g_defences <= 6) {
            RT_LOGF(RT_TAG_HLE, "classic co-op: partner AI defends (%s), hit in %.1f frames\n",
                    g_defender.action == Defence::SpotDodge ? "spot dodge"
                    : g_defender.action == Defence::Roll    ? "roll"
                    : g_defender.action == Defence::AirDodge ? "air dodge"
                                                             : "shield",
                    threat.frames);
        }
        WriteController(ai, pad);
        return;
    }
    ++g_bossFrame;
    Point hand;
    if (!NearestHand(senses.self, hand)) {
        if (g_bossFrame == 600) RT_LOGF(RT_TAG_HLE, "classic co-op: partner AI: no hand found\n");
        return;
    }
    pad = PadState{};
    if (g_match.fighter == kOlimar) {
        // His Pikmin are in three lists (near him and away); a new one is not at once in the list of followers.
        int counts[3] = {-1, -1, -1};
        int pikmin = -1;
        if (senses.fighter != 0 && Memory::Contains(senses.fighter + kPikminLists, 3 * kPikminListBytes)) {
            for (int i = 0; i < 3; ++i) {
                const uint32_t list = senses.fighter + kPikminLists + i * kPikminListBytes;
                if (Memory::Read32(list) != kPikminListVtable) break;
                const int count = SoListSize(Memory::Read32(list + 4));
                if (count < 0 || count > 10) break;
                counts[i] = count;
            }
        }
        if (counts[2] >= 0) pikmin = counts[0] + counts[1] + counts[2];
        const bool was = g_pluck.plucking;
        pad = OlimarSpecials(g_pluck, senses.self, hand, g_bossFrame, pikmin, senses.grounded);
        if (was != g_pluck.plucking && g_pluckLogs < 12) {
            ++g_pluckLogs;
            RT_LOGF(RT_TAG_HLE, "classic co-op: partner Olimar %s plucking; Pikmin lists %d/%d/%d\n",
                    g_pluck.plucking ? "starts" : "stops", counts[0], counts[1], counts[2]);
        }
    }
    if (!pad.drive) pad = FightHand(senses.self, hand, g_bossFrame, level);
    if (!pad.drive) return;
    if (!g_loggedHand) {
        g_loggedHand = true;
        RT_LOGF(RT_TAG_HLE, "classic co-op: partner AI goes for the hand at (%.1f, %.1f) from (%.1f, %.1f)\n",
                hand.x, hand.y, senses.self.x, senses.self.y);
    }
    WriteController(ai, pad);
}

static void ResetSlot(CpuContext* ctx, uint32_t modeAddress, int index) {
    Call(ctx, func_8004FF3C, modeAddress + kSlotBase + static_cast<uint32_t>(index) * kSlotSize,
         static_cast<uint32_t>(index));
}

// Classic Mode only ever sets up slots 0..3, so what the last match left beyond them has to be cleared here.
static void ClearExtraSlots(CpuContext* ctx) {
    const bool wasTargets = g_match.targets;  // its partner is in slot 4, which the next stage expects empty
    g_match = Match{};
    ForgetSenses();
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    const uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    if (wasTargets && Slot(mode, kBossPartnerSlot)[kState] != kStateNone) ResetSlot(ctx, modeAddress, kBossPartnerSlot);
    for (int i = kFifthSlot; i < kSlotCount; ++i) {
        if (Slot(mode, i)[kState] != kStateNone) ResetSlot(ctx, modeAddress, i);
    }
}

// Gives the partner a costume no other fighter of the same character wears, and remembers the match.
// A human partner's name tag in battle. The game copies the tag's text (12 bytes at the tag's record + 0xE0 in the
// global record) into the slot at +0x0C, and takes the show-tag bit (slot[0x1B] & 0x40) from the record's byte 0xEC;
// it does that for the slots its own setup fills, and the partner's was filled here.
static void ApplyPartnerTag(uint8_t* mode, int slotIndex, const Config& config) {
    if (!config.human || config.nameTag < 0 || config.nameTag >= kNoNameTag) return;
    if (!Memory::Contains(kGameGlobalPointer, 4)) return;
    const uint32_t global = Memory::Read32(kGameGlobalPointer);
    if (global == 0 || !Memory::Contains(global + 0x28, 4)) return;
    const uint32_t table = Memory::Read32(global + 0x28);
    const uint32_t record = table + static_cast<uint32_t>(config.nameTag) * 0x124u;
    if (table == 0 || !Memory::Contains(record, 0xF0)) return;
    uint8_t* slot = Slot(mode, slotIndex);
    if (Memory::Read16(record + 0xE0) == 0) {
        slot[0x1B] &= static_cast<uint8_t>(~0x40);
        RT_LOGF(RT_TAG_HLE, "classic co-op: partner name tag %d has no text\n", config.nameTag);
        return;
    }
    std::memcpy(slot + kNameTagText, Memory::GetPointer(record + 0xE0, 12), 12);
    slot[kNameTag] = static_cast<uint8_t>(config.nameTag);
    slot[0x1B] = static_cast<uint8_t>((slot[0x1B] & ~0x40) | (Memory::Read8(record + 0xEC) == 1 ? 0x40 : 0));
    RT_LOGF(RT_TAG_HLE, "classic co-op: partner name tag %d in slot %d (profile %u, flags 0x%02X, shown %d)\n", config.nameTag,
            slotIndex, static_cast<unsigned>(slot[kProfile]), static_cast<unsigned>(slot[kProfileFlags]), (slot[0x1B] & 0x40) != 0);
}

static void Remember(CpuContext* ctx, uint8_t* mode, const Config& config, const Plan& plan, bool boss,
                     int changedSlot = -1, uint8_t* corps = nullptr, bool targets = false) {
    g_cpuLevel = config.cpuLevel;
    const int partnerSlot = boss || targets ? kBossPartnerSlot : kPartnerSlot;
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
    if (plan.teamStage && corps != nullptr) {
        const int waves = MoveWaveColors(mode, corps, partnerSlot, colorsOf);
        if (waves > 0) RT_LOGF(RT_TAG_HLE, "classic co-op: %d team member(s) recolored to keep the partner's color\n", waves);
    }
    ApplyPartnerTag(mode, partnerSlot, config);
    ApplySafetyStock(mode);
    g_partnerStocks = partner[kStock];

    g_match.active = true;
    g_match.boss = boss;
    g_match.targets = targets;
    g_match.human = config.human;
    g_match.teamStage = plan.teamStage;
    g_match.fighters = boss || targets ? 2 : plan.fighters();
    g_match.partnerSlot = partnerSlot;
    g_match.fighter = static_cast<uint8_t>(plan.fighter);
    g_match.gameMode = static_cast<uint8_t>(mode[kGameModeByte] >> 2);
    g_match.stageKind = StageKindOf(mode);
    g_partnerHudColor = config.hudColor;
    std::memcpy(g_partner, partner, kSlotSize);

    RT_LOGF(RT_TAG_HLE, "classic co-op: partner joined: fighter 0x%02X, %s, level %d, controller %u, %d fighters%s\n",
            plan.fighter, config.human ? "human" : "CPU", config.cpuLevel,
            static_cast<unsigned>(partner[kController]), g_match.fighters,
            boss ? " (final boss)" : targets ? " (Break the Targets)" : plan.teamStage ? " (team stage)" : "");
}

// Before a stage is set up (r3: the sequence). The first stage starts a run.
static void NewRun(uint32_t sequence) {
    g_match.active = false;
    if (Memory::Contains(sequence + 0x14, 4) && Memory::Read32(sequence + 0x14) == 0) {
        g_partnerStocks = 0;
        g_onsets = OnsetTable{};  // what the last run learned about the hands' attacks
    }
}

// Co-op needs the second panel of the Classic screen: Human or CPU, with a fighter. An empty panel is plain Classic.
static bool PartnerChosen() {
#ifdef CLASSIC_COOP_TEST  // the test harness has no select screen
    {
        const Config config = LoadConfig();
        g_pick.valid = true;
        g_pick.human = config.human;
        g_pick.fighter = config.fighter;
        g_pick.color = config.color < 0 ? 0 : config.color;
        g_pick.level = config.cpuLevel;
        g_pick.controller = config.port - 1;
    }
#endif
    return g_pick.valid;
}

// Break the Targets with a second human: both fighters on the stage (a CPU partner sits it out, see MakePlan).
static void AddTargetsPartner(CpuContext* ctx, uint8_t* mode, uint32_t modeAddress, const Config& config) {
    const Plan plan = MakeTargetsPlan(mode, config);
    if (plan.verdict != Verdict::Join) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no partner on this stage: %s\n", Reason(plan.verdict));
        return;
    }
    JoinTargets(mode, config, plan, [&](int index) { ResetSlot(ctx, modeAddress, index); });
    Remember(ctx, mode, config, plan, false, -1, nullptr, true);
    RT_LOGF(RT_TAG_HLE, "classic co-op: Break the Targets: player 2 plays in slot %d\n", kBossPartnerSlot + 1);
}

static void AddPartner(CpuContext* ctx) {
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    const uint32_t corpsAddress = GameGlobalMember(kGlobalCorps, kCorpsBytes);
    uint8_t* corps = corpsAddress != 0 ? Memory::GetPointer(corpsAddress, kCorpsBytes) : nullptr;

    if (!PartnerChosen()) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2 was empty, solo\n");
        return;
    }
    Config config = ApplyPick(LoadConfig(), g_pick);
    config.stocks = g_partnerStocks;
    if (config.human && StageKindOf(mode) == kBreakTheTargetsStage) {
        AddTargetsPartner(ctx, mode, modeAddress, config);
        return;
    }
    const Plan plan = MakePlan(mode, corps, config);
    if (plan.verdict != Verdict::Join) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no partner on this stage: %s\n", Reason(plan.verdict));
        return;
    }
    const int team = plan.teamStage ? corps[kCorpsCharacter] : -1;
    const int changedSlot =
        Join(mode, corps, config, plan, [&](int index) { ResetSlot(ctx, modeAddress, index); });
    if (plan.teamStage && corps[kCorpsCharacter] != team) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no memory for five Kirbys and Trainers: the team plays 0x%02X\n",
                corps[kCorpsCharacter]);
    }
    if (changedSlot >= 0) {
        RT_LOGF(RT_TAG_HLE,
                "classic co-op: fifth fighter changed: enemy in player %d's place now plays 0x%02X, partner keeps 0x%02X\n",
                changedSlot + 1, Slot(mode, changedSlot)[kCharacter], plan.fighter);
    }
    Remember(ctx, mode, config, plan, false, changedSlot, corps);
}

static void AddBossPartner(CpuContext* ctx) {
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);

    if (!PartnerChosen()) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2 was empty, solo\n");
        return;
    }
    Config config = ApplyPick(LoadConfig(), g_pick);
    config.stocks = g_partnerStocks;
    const Plan plan = MakeBossPlan(mode, config);
    if (plan.verdict != Verdict::Join) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: no partner on the final boss: %s\n", Reason(plan.verdict));
        return;
    }
    JoinBoss(mode, config, plan, [&](int index) { ResetSlot(ctx, modeAddress, index); });
    Remember(ctx, mode, config, plan, true);
    g_bossFrame = 0;
    g_loggedHand = false;
}

// A Continue: player 1 and the partner start over with full lives. `modeAddress` slot 0 holds the full number.
static void RestoreAfterContinue() {
    const uint32_t modeAddress = GameGlobalMember(kGlobalModeMelee, kModeBytes);
    if (modeAddress == 0) return;
    uint8_t* mode = Memory::GetPointer(modeAddress, kModeBytes);
    g_partnerStocks = Slot(mode, 0)[kStock];
    if (!g_match.active || StageKindOf(mode) != g_match.stageKind) return;
    g_partner[kStock] = static_cast<uint8_t>(g_partnerStocks);
    const uint32_t corpsAddress = g_match.teamStage ? GameGlobalMember(kGlobalCorps, kCorpsBytes) : 0;
    if (corpsAddress != 0 &&
        RestoreTeamPartner(mode, Memory::GetPointer(corpsAddress, kCorpsBytes), g_partner, g_match.fighters)) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: Continue: partner restored on the team stage\n");
    }
    uint8_t* partner = Slot(mode, g_match.partnerSlot);
    if (partner[kState] != kStateNone && partner[kCharacter] == g_match.fighter) {
        partner[kStock] = static_cast<uint8_t>(g_partnerStocks);
    }
}

// The match has ended (r3: the match rule): note the lives the partner has left, as the game does for player 1.
static void KeepPartnerStocks(uint32_t rule) {
    const uint8_t* mode = OurMatch();
    if (mode == nullptr || g_match.targets || !Memory::Contains(rule + 0xCC, 4)) return;  // the bonus stage costs no lives
    const uint8_t* partner = Slot(mode, g_match.partnerSlot);
    int left = -1;
    if (g_match.boss) {
        left = partner[kStock];  // the boss stage's KO handler counts them down here
    } else {
        const int number = partner[kPlayerNumber];
        const uint32_t records = Memory::Read32(rule + 0xCC);
        const uint32_t address = records + kResultFirst + static_cast<uint32_t>(number) * kResultBytes;
        if (number >= kResultPlayers || !Memory::Contains(address, kResultStocks + 1)) return;
        const uint8_t* record = Memory::GetPointer(address, kResultStocks + 1);
        if (record[kResultState] == kStateNone) return;
        left = record[kResultStocks];
    }
    const int carried = CarriedStocks(left);
    if (carried != g_partnerStocks) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: partner ends the stage with %d lives, starts the next with %d\n", left,
                carried);
    }
    g_partnerStocks = carried;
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
    const uint32_t adventure = player != 0 ? GameGlobalMember(kGlobalAdventure, kAdventureReserve + 1) : 0;
    if (adventure == 0) {
        func_80950184(ctx);
        return;
    }
    uint8_t* state = Memory::GetPointer(rebirth + kRebirthState, 1);
    uint8_t* reserve = Memory::GetPointer(adventure + kAdventureReserve, 1);
    // The partner's life count is the match slot's; player 1's is the reserve of spare lives plus the one it is on.
    uint8_t* partnerStock = const_cast<uint8_t*>(Slot(mode, g_match.partnerSlot)) + kStock;
    if (Memory::Read32(player + kRebirthPlayerSlot) != static_cast<uint32_t>(g_match.partnerSlot)) {
        // Player 1's: out of spare lives, and the partner has two or more: it gives one, which this update takes as
        // the spare life (the same as the last of them, which is also what a fighter coming back with one left does).
        // Two humans only (a CPU ally gives nothing: player 1 out of lives ends the fight). The game takes the KO and
        // decides in one call of this update when player 1 has no spare life left, so the loan has to be there
        // before: player 1 always has a spare life while the partner has two or more.
        if (g_match.human && static_cast<int8_t>(*reserve) <= 0 && static_cast<int8_t>(*partnerStock) >= 2) {
            --*partnerStock;
            *reserve = 1;
            RT_LOGF(RT_TAG_HLE, "classic co-op: shared stock: player 1 took one from the partner (%d left)\n",
                    static_cast<int8_t>(*partnerStock));
        }
        func_80950184(ctx);
        return;
    }
    const int lives = static_cast<int8_t>(*partnerStock);
    if (*state == 1) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: partner KO'd, %d lives left, P1's reserve stays %d\n", lives,
                static_cast<int8_t>(*reserve));
    }
    // Out of lives, with player 1 on two or more: one of its spare lives is the partner's one.
    if (lives <= 0 && *state == 1 && static_cast<int8_t>(*reserve) >= 1) {
        --*reserve;
        *partnerStock = 1;
        RT_LOGF(RT_TAG_HLE, "classic co-op: shared stock: the partner took one from player 1 (%d spare left)\n",
                static_cast<int8_t>(*reserve));
    } else if (lives <= 0 && *state >= 1 && *state <= 3) {
        *state = 0;  // out: stays KO'd
    }
    const uint8_t kept = *reserve;
    *reserve = 0;
    func_80950184(ctx);
    *reserve = kept;
}

// Shared stocks on a stage with the stock rule on. The game takes the life in ftManager::setDead: the count of the
// owner of the entry that died goes down by one, and at zero that fighter is out. A player on the last life who dies
// while the other has two or more is given one of theirs first, so the count the game lowers is 2 and the player
// comes back with 1. Only guest memory is read, so both devices make the same call on the same frame.
constexpr uint32_t kFtManagerEntries = 0x154u;    // ftEntryManager *
constexpr uint32_t kFtManagerStockRule = 0x6Au;   // byte: the rule counts stocks
constexpr uint32_t kFtManagerNoStockLoss = 0x6Du; // byte: another rule takes the KO (the lives are not lowered here)
constexpr uint32_t kFtEntrySize = 0x244u;
constexpr uint32_t kFtEntryOwner = 0x28u;         // ftOwner *
constexpr uint32_t kFtEntryLeader = 0x50u;        // entry id the life comes from (-1: its own)
constexpr uint32_t kFtOwnerWritable = 0x0Au;      // byte: 1 when the count may be written
constexpr uint32_t kFtOwnerStock = 0x34u;         // int32 in what the ftOwner points to; -1: infinite

static uint32_t EntryOf(uint32_t manager, uint32_t id) {
    const uint32_t entryManager = ReadPointer(manager + kFtManagerEntries, 4);
    id &= 0xFFu;  // the game's ids carry a counter above the index (0x00410001: entry 1)
    if (entryManager == 0) return 0;
    const uint32_t entries = ReadPointer(entryManager, (id + 1) * kFtEntrySize);
    return entries == 0 ? 0 : entries + id * kFtEntrySize;
}

// The address of the life count of entry `id`'s owner, 0 if it cannot be changed.
static uint32_t StockOf(uint32_t manager, uint32_t id) {
    const uint32_t entry = EntryOf(manager, id);
    if (entry == 0 || !Memory::Contains(entry, kFtEntryOwner + 4)) return 0;
    const uint32_t owner = Memory::Read32(entry + kFtEntryOwner);
    if (owner == 0 || !Memory::Contains(owner, kFtOwnerWritable + 1) || *Memory::GetPointer(owner + kFtOwnerWritable, 1) != 1) return 0;
    const uint32_t data = ReadPointer(owner, kFtOwnerStock + 4);
    return data == 0 ? 0 : data + kFtOwnerStock;
}

static uint32_t EntryIdOfPlayer(CpuContext* ctx, uint32_t manager, int player) {
    ctx->gpr[3] = manager;
    ctx->gpr[4] = static_cast<uint32_t>(player);
    func_80815C40(ctx);
    return ctx->gpr[3];
}

static void SetDead(CpuContext* ctx) {
    const CpuContext saved = *ctx;
    const uint32_t manager = saved.gpr[3];
    const uint32_t id = saved.gpr[4];
    if (OurMatch() != nullptr && !g_match.targets && Memory::Contains(manager, kFtManagerNoStockLoss + 1) &&
        *Memory::GetPointer(manager + kFtManagerStockRule, 1) == 1 && *Memory::GetPointer(manager + kFtManagerNoStockLoss, 1) == 0) {
        // The life comes from the entry's leader when it has one (a second body of the same player).
        const uint32_t entry = EntryOf(manager, id);
        uint32_t dying = id;
        if (entry != 0 && Memory::Contains(entry, kFtEntryLeader + 4)) {
            const uint32_t leader = Memory::Read32(entry + kFtEntryLeader);
            if (leader != 0xFFFFFFFFu) dying = leader;
        }
        const uint32_t one = EntryIdOfPlayer(ctx, manager, 0);
        const uint32_t two = EntryIdOfPlayer(ctx, manager, g_match.partnerSlot);
        *ctx = saved;
        if (one != 0xFFFFFFFFu && two != 0xFFFFFFFFu && one != two && (dying == one || dying == two)) {
            const uint32_t mine = StockOf(manager, dying);
            const uint32_t theirs = StockOf(manager, dying == one ? two : one);
            RT_LOGF(RT_TAG_HLE, "classic co-op: KO: %s, lives %d, the other's %d\n", dying == one ? "player 1" : "the partner",
                    mine != 0 ? static_cast<int32_t>(Memory::Read32(mine)) : -99,
                    theirs != 0 ? static_cast<int32_t>(Memory::Read32(theirs)) : -99);
            if (g_match.human && mine != 0 && theirs != 0 && Memory::Read32(mine) == 1 && static_cast<int32_t>(Memory::Read32(theirs)) >= 2) {
                Memory::Write32(theirs, Memory::Read32(theirs) - 1);
                Memory::Write32(mine, 2);  // the KO below lowers it to 1
                g_borrowedByKo = true;
                RT_LOGF(RT_TAG_HLE, "classic co-op: shared stock: %s took one from %s (%u left)\n", dying == one ? "player 1" : "the partner",
                        dying == one ? "the partner" : "player 1", Memory::Read32(theirs));
            }
        }
    }
    *ctx = saved;
    func_80816018(ctx);
}

// Team VS lets a player who is out of lives press Start to take one from a teammate with two or more: sora_melee
// 0x809583EC runs every frame, starts by choosing (from the game mode byte, the stock rule and a flag) whether the
// match has the feature, and keeps that in the rule's byte 0x248. Classic Mode is not in its list. Player 1 and the
// partner are on one team (FillPartner), which is what the routine's search for a donor needs, so it is enough to
// switch it on for them. The rest (the donor's life, the player's return, the sound) is the game's own.
constexpr uint32_t kRuleShareOn = 0x248u;
constexpr uint32_t kRuleShareState = 0x250u;
constexpr uint32_t kRuleShareWaiting = 0xC74u;

static void ShareUpdate(CpuContext* ctx) {
    const uint32_t rule = ctx->gpr[3];
    const uint8_t* mode = OurMatch();
    const bool ours = mode != nullptr && g_match.human && !g_match.targets && Memory::Contains(rule, kRuleShareState + 4);
    func_809583EC(ctx);
    if (!ours || Memory::Read32(rule + kRuleShareState) != kRuleShareWaiting) return;
    uint8_t* on = Memory::GetPointer(rule + kRuleShareOn, 1);
    const bool stockRule = ((mode[9] >> 5) & 7) == 1;  // the game's own test (rlwinm 27, 29..31): the rule field
    static uint32_t lastLogged = 0;
    if (*on == 0 && stockRule) {
        *on = 1;
        RT_LOGF(RT_TAG_HLE, "classic co-op: Start shares a life: on (game mode 0x%02X)\n", g_match.gameMode);
    } else if (*on == 0 && g_frames - lastLogged > 600) {
        lastLogged = g_frames;
        RT_LOGF(RT_TAG_HLE, "classic co-op: Start shares a life: off, the stock rule is not on (mode byte 9 = 0x%02X)\n", mode[9]);
    }
}

// The stage is won with player 1 out of lives (the partner finished it): player 1 starts the next with one. Run after
// the game has written the results; the record of player 1 is the first, as for the partner in KeepPartnerStocks.
// Called every frame by the match rule's update: only notes how the stage stands (the grant is made when the next one
// is set up, GrantSafetyStock), because the results' lives are also what the Start button's share reads.
static void GrantSafetyStock(uint32_t rule) {
    const uint8_t* mode = OurMatch();
    if (mode == nullptr || g_match.targets || g_match.boss || !Memory::Contains(rule + 0xCC, 4)) return;
    const uint32_t records = Memory::Read32(rule + 0xCC);
    const uint8_t* player = Slot(mode, 0);
    const uint8_t* partner = Slot(mode, g_match.partnerSlot);
    const int one = player[kPlayerNumber];
    const int two = partner[kPlayerNumber];
    if (one >= kResultPlayers || two >= kResultPlayers) return;
    const uint32_t first = records + kResultFirst + static_cast<uint32_t>(one) * kResultBytes;
    const uint32_t second = records + kResultFirst + static_cast<uint32_t>(two) * kResultBytes;
    if (!Memory::Contains(first, kResultStocks + 1) || !Memory::Contains(second, kResultStocks + 1)) return;
    const uint8_t* oneRecord = Memory::GetPointer(first, kResultStocks + 1);
    const uint8_t* twoRecord = Memory::GetPointer(second, kResultStocks + 1);
    if (oneRecord[kResultState] == kStateNone) return;
    const int ownLeft = static_cast<int8_t>(oneRecord[kResultStocks]);
    const int partnerLeft = static_cast<int8_t>(twoRecord[kResultStocks]);
    if (ownLeft != g_lastOwnLeft || partnerLeft != g_lastPartnerLeft) {
        g_lastOwnLeft = ownLeft;
        g_lastPartnerLeft = partnerLeft;
        RT_LOGF(RT_TAG_HLE, "classic co-op: lives now: player 1 has %d, the partner %d\n", ownLeft, partnerLeft);
    }
    g_playerOut = g_match.human && ownLeft == 0 && partnerLeft > 0;
}

// A stage is being set up: player 1 left the last one with no lives while the partner had some, so starts this one with 1.
static void ApplySafetyStock(uint8_t* mode) {
    if (!g_playerOut) return;
    g_playerOut = false;
    g_lastOwnLeft = g_lastPartnerLeft = -2;
    uint8_t* player = Slot(mode, 0);
    if (static_cast<int8_t>(player[kStock]) < 1) {
        player[kStock] = 1;
        RT_LOGF(RT_TAG_HLE, "classic co-op: safety stock: player 1 starts this stage with 1 life\n");
    }
}

// The player whose fighter the current match has no memory for: the fifth on a stage, the partner against the
// hands (that scene only has fighter heaps for two). -1 when the match needs no help.
static int ExtraSlot() {
    if (OurMatch() == nullptr) return -1;
    if (g_match.boss || g_match.targets) return g_match.partnerSlot;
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
    // Kirby (kind 6) and Pokemon Trainer (0x1D/0x1F/0x21) need names for their extra areas: borrow those of a player
    // whose fighter does not use them (a hand is not a fighter).
    const bool subHeaps = kind == 6 || kind == 0x1D || kind == 0x1F || kind == 0x21;
    const uint32_t lender = slots + static_cast<uint32_t>(SubHeapLender(g_match.boss || g_match.targets, g_match.fighter)) * kFtSlotSize;
    for (const uint32_t offset : kFtSlotSubHeapIds) {
        Memory::Write32(slot + offset, subHeaps ? Memory::Read32(lender + offset) : 0xFF);
    }
    RT_LOGF(RT_TAG_HLE, "classic co-op: player %d (kind 0x%02X) loads into the extra heap\n", index + 1, kind);
}

// Before the game creates or drops player loaders (r4 points to the mask on the caller's stack).
static void PrepareLoaders(CpuContext* ctx) {
    const uint32_t address = ctx->gpr[4];
    if (!Memory::Contains(address, 4)) return;
    const int extra = ExtraSlot();
    const Loaders wanted = extra < 0 ? Loaders::Vanilla
                         : g_match.boss ? Loaders::Boss : g_match.targets ? Loaders::Targets : Loaders::Five;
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
    const bool help = (g_match.boss || g_match.targets) && Memory::Contains(loader, 0x60) && Memory::Contains(entry, 16) &&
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
// Reads a port's pad. `pressed` is the buttons that went down this frame (gfPadStatus +0xC).
static bool PadPoll(CpuContext* ctx, int port, uint32_t* pressed = nullptr) {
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
    const bool connected = *Memory::GetPointer(status + kPadStatusError, 1) == 0;
    if (pressed != nullptr) *pressed = connected ? Memory::Read32(status + kPadPressed) : 0;
    return connected;
}

static bool ControllerConnected(CpuContext* ctx, int port) { return PadPoll(ctx, port); }

// The screen is about to find out who controls its panels (r3 the task, r4 int controller[4]).
static void SetUpSelect(CpuContext* ctx) {
    const uint32_t task = ctx->gpr[3];
    const uint32_t controllers = ctx->gpr[4];
    g_twoPanels = false;
    g_cpuPanel = false;
    g_defaultToken = false;
    g_bannerOurs = false;
    g_gameBanner = false;
    g_openHuman = false;
    g_badgeSeen = 0;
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
    // Panel 2 opens as the last session's choice; a human without a controller is a CPU with the same fighter.
    // The first time it is empty (N/A) and player 1 or 2 fills it with the panel's top button.
    const bool remembered = g_pick.valid;
    // Nothing remembered: panel 2 is a CPU with the default token, as in Training, so that it is on the screen and can be
    // dragged; left where it is, it means no partner.
    g_cpuPanel = !remembered || !g_pick.human || second < 0;
    g_defaultToken = !remembered;
    g_openHuman = !remembered && NetplaySession::Active();
    if (remembered) {
        const uint32_t selectKind = Call(ctx, func_800AF708, static_cast<uint32_t>(config.fighter));
        *ctx = saved;
        PresetPanel(sel, config, static_cast<uint8_t>(selectKind));
    }
    Memory::Write32(controllers + 4, static_cast<uint32_t>(second));
    g_twoPanels = true;
    if (g_defaultToken) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: character select: panel 2 is a CPU with the default token, controller on port %d\n", second + 1);
    } else if (g_cpuPanel) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: character select: panel 2 is a CPU (fighter 0x%02X)\n", g_pick.fighter);
    } else {
        RT_LOGF(RT_TAG_HLE, "classic co-op: character select: player 2 on controller port %d\n", second + 1);
    }
}

static uint32_t PanelArea(uint32_t task, int index) {
    if (!Memory::Contains(task, kSelTaskBytes)) return 0;
    const uint32_t area = Memory::Read32(task + kAreaList + 4u * static_cast<uint32_t>(index));
    return Memory::Contains(area, kAreaBytes) ? area : 0;
}

// What the screen does when a hand lets go of a panel's coin (the coin is the panel's token).
static void ReleaseCoin(CpuContext* ctx, uint32_t area) {
    const uint32_t coin = Memory::Read32(area + kAreaCoin);
    if (coin == 0 || !Memory::Contains(coin, 0x20)) return;
    const uint32_t hand = Memory::Read32(coin + kCoinHolder);
    if (hand == 0 || !Memory::Contains(hand, kHandBytes)) return;
    const CpuContext saved = *ctx;
    Call(ctx, func_8069ECAC, coin, 0);
    Memory::Write32(hand + kHandCoin, 0);
    Memory::Write32(hand + kHandFrame, Memory::Read32(kHandFrameFree));
    Call(ctx, func_8069C838, hand);
    *ctx = saved;
}

// ... and when a hand takes it, as a click on the Human button does for a panel with no fighter yet.
static void GiveCoin(CpuContext* ctx, uint32_t area) {
    const uint32_t coin = Memory::Read32(area + kAreaCoin);
    const uint32_t hand = Memory::Read32(area + kAreaHand);
    if (coin == 0 || hand == 0 || !Memory::Contains(coin, 0x20) || !Memory::Contains(hand, kHandBytes)) return;
    if (Memory::Read32(area + kAreaState) != kNoSelectKind) return;
    if (Memory::Read32(coin + kCoinHolder) != 0 || Memory::Read32(hand + kHandCoin) != 0) return;
    const CpuContext saved = *ctx;
    Call(ctx, func_8069ECAC, coin, hand);
    Memory::Write32(hand + kHandCoin, coin);
    Memory::Write32(hand + kHandFrame, Memory::Read32(kHandFrameHolding));
    Call(ctx, func_8069C838, hand);
    *ctx = saved;
}

static void SetPanelKind(CpuContext* ctx, uint32_t task, int panel, int kind) {
    const CpuContext saved = *ctx;
    Call(ctx, func_8068BE7C, task, static_cast<uint32_t>(panel), static_cast<uint32_t>(kind));
    *ctx = saved;
}

// The screen is about to create a panel (r4 its number). Built as for Training, the second one is a CPU's.
static void CreatePanel(CpuContext* ctx) {
    const uint32_t task = ctx->gpr[3];
    const uint32_t index = ctx->gpr[4];
    uint8_t* sel = g_cpuPanel && index == 1 ? ClassicSelect() : nullptr;
    if (sel != nullptr) {
        sel[kSelMode] = kSelTraining;
        func_80685684(ctx);
        sel[kSelMode] = kSelClassic;
        if (g_defaultToken) {
            const uint32_t area = PanelArea(task, 1);
            g_defaultState = area != 0 ? Memory::Read32(area + kAreaState) : 0;
            RT_LOGF(RT_TAG_HLE, "classic co-op: character select: default token in state 0x%02X\n", g_defaultState);
        }
        return;
    }
    func_80685684(ctx);
}

// Before the screen saves: a panel whose token was never put on a fighter would be saved as a random one.
static void NoteUnplaced(uint32_t task) {
    g_unplaced = false;
    if (!g_twoPanels || ClassicSelect() == nullptr) return;
    const uint32_t area = PanelArea(task, 1);
    if (area == 0) return;
    const uint32_t state = Memory::Read32(area + kAreaState);
    const uint32_t kind = Memory::Read32(area + kAreaKind);
    g_unplaced = kind != static_cast<uint32_t>(kKindNone) && (state == kNoSelectKind || state == kTrayState);
}

// The screen has saved its choices.
static void ReadSelect() {
    if (!g_twoPanels) return;
    uint8_t* sel = ClassicSelect();
    if (sel == nullptr) return;
    if (g_unplaced) sel[kSelPlayers + kSlotSize + kSelState] = kStateNone;
    g_pick = ReadPick(sel);
    if (!g_pick.valid) {
        RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2 is empty, Classic Mode stays solo\n");
        return;
    }
    RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2: fighter 0x%02X, color %d, %s, level %d\n", g_pick.fighter,
            g_pick.color, g_pick.human ? "human" : "CPU", g_pick.level);
}

// Stage::processAnim (r3: the stage) copies the stage's camera parameters to the camera controller every frame. With
// a partner (human or CPU) the stage's farthest camera distance (parameter +0x14) is raised for the call, so the camera
// pulls back further as the players move apart; the stage's own value is put back afterwards.
static constexpr uint32_t kStageCameraParams = 0x78;
static constexpr uint32_t kCameraMaxDistance = 0x14;
static constexpr float kCameraZoomOut = 1.4f;

static void StageCamera(CpuContext* ctx) {
    const uint32_t stage = ctx->gpr[3];
    uint32_t field = 0;
    uint32_t original = 0;
    uint32_t scaled = 0;
    if (g_match.active && Memory::Contains(stage + kStageCameraParams, 4)) {
        const uint32_t params = Memory::Read32(stage + kStageCameraParams);
        if (params != 0 && Memory::Contains(params, 0x40)) {
            original = Memory::Read32(params + kCameraMaxDistance);
            const float distance = std::bit_cast<float>(original);
            if (distance > 100.0f && distance < 20000.0f) {
                scaled = std::bit_cast<uint32_t>(distance * kCameraZoomOut);
                field = params + kCameraMaxDistance;
                Memory::Write32(field, scaled);
            }
        }
    }
    func_8092CC9C(ctx);
    if (field != 0 && Memory::Read32(field) == scaled) Memory::Write32(field, original);
}

// What the screen does when a panel becomes a CPU's (its click handler, 0x8068B814): the token goes to the tray.
static void PutTokenInTray(CpuContext* ctx, uint32_t task, uint32_t area) {
    const uint32_t coin = Memory::Read32(area + kAreaCoin);
    if (coin == 0 || !Memory::Contains(coin, 0x20) || Memory::Read32(area + kAreaState) != kNoSelectKind) return;
    constexpr uint32_t kFrame = 0x80u;
    const uint32_t stack = ctx->gpr[1];
    const uint32_t frame = (stack - kFrame) & ~0xFu;
    if (!Memory::Contains(frame, kFrame)) return;
    const CpuContext saved = *ctx;
    Memory::Write32(frame, stack);
    ctx->gpr[1] = frame;
    const uint32_t position = frame + 0x10;
    Call(ctx, func_80696F60, area, kTrayState);
    Call(ctx, func_806903C8, task, position, kTrayState);
    Call(ctx, func_8069E4B8, coin, position);
    Call(ctx, func_8068AF60, task, Memory::Read32(area + 0x1B0), kTrayState);
    *ctx = saved;
}

// A click on panel 2's top button: its kind goes CPU -> N/A (-> Human, when the second pad is plugged in) -> CPU.
static void CyclePanelKind(CpuContext* ctx, uint32_t task, uint32_t first, uint32_t second) {
    int sequence[3] = {kKindCpu, kKindNone, -1};
    int count = 2;
    if (static_cast<int32_t>(Memory::Read32(second + kAreaController)) >= 0) {
        sequence[0] = kKindHuman;
        sequence[1] = kKindCpu;
        sequence[2] = kKindNone;
        count = 3;
    }
    (void)first;
    const int kind = static_cast<int>(Memory::Read32(second + kAreaKind));
    int at = -1;
    for (int i = 0; i < count; ++i) {
        if (sequence[i] == kind) at = i;
    }
    const int next = sequence[(at + 1) % count];
    const CpuContext saved = *ctx;
    if (next == kKindNone) {
        ReleaseCoin(ctx, second);
        SetPanelKind(ctx, task, 1, kKindNone);
    } else if (next == kKindCpu) {
        SetPanelKind(ctx, task, 1, kKindCpu);
        ReleaseCoin(ctx, second);
        PutTokenInTray(ctx, task, second);
    } else {
        if (Memory::Read32(second + kAreaState) == kTrayState) Call(ctx, func_80696F60, second, kNoSelectKind);
        SetPanelKind(ctx, task, 1, kKindHuman);
        GiveCoin(ctx, second);
    }
    *ctx = saved;
    RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2 button: kind %d -> %d (0 N/A, 1 human, 2 CPU)\n", kind, next);
}

// A click on the screen (r3 task, r4 the clicking pad's panel, r5 its pad status). Panel 1's top button stays locked:
// it is panel 2's that player 1 and 2 use. The game's own cycle skips N/A and Human for a CPU panel, so a press on
// panel 2's button is answered here.
static void PanelClick(CpuContext* ctx) {
    const uint32_t task = ctx->gpr[3];
    const uint32_t clicker = ctx->gpr[4];
    const uint32_t pad = ctx->gpr[5];
    if (g_twoPanels && ClassicSelect() != nullptr && clicker < 2) {
        const uint32_t area = PanelArea(task, static_cast<int>(clicker));
        const uint32_t hand = area != 0 ? Memory::Read32(area + kAreaHand) : 0;
        const uint32_t stack = ctx->gpr[1];
        const uint32_t frame = (stack - 0x40u) & ~0xFu;
        if (hand != 0 && Memory::Contains(frame, 0x40)) {
            const CpuContext saved = *ctx;
            Memory::Write32(frame, stack);
            Memory::Write32(frame + 8, 0xFFFFFFFFu);
            ctx->gpr[1] = frame;
            const uint32_t button = Call(ctx, func_8069DB68, hand, frame + 8, 0);
            const uint32_t target = Memory::Read32(frame + 8);
            *ctx = saved;
            if (button != 0 && Memory::Contains(pad, 0x10) && (Memory::Read32(pad + kPadPressed) & kPadA) != 0) {
                RT_LOGF(RT_TAG_HLE, "classic co-op: A on button 0x%02X of panel %u (pad %u)\n", button, target + 1, clicker + 1);
            }
            if (button == kButtonKind && target == 0) return;
            // A press moves the hand a little (it closes), so the button answered on the press can be the one below
            // the top button (the CPU's 0x1F): the top button counts when the pointer was on it a moment before.
            const bool recentBadge = g_badgeSeen != 0 && g_frames - g_badgeSeen < kBadgeFrames;
            if ((button == kButtonKind || (button == 0x1Fu && recentBadge)) && target == 1) {
                const uint32_t second = PanelArea(task, 1);
                if (second != 0 && Memory::Contains(pad, 0x10)) {
                    uint32_t pressed = Memory::Read32(pad + kPadPressed);
                    if ((pressed & kPadA) == 0) {
                        const int32_t port = static_cast<int32_t>(Memory::Read32(area + kAreaController));
                        const CpuContext before = *ctx;
                        uint32_t polled = 0;
                        if (port >= 0 && PadPoll(ctx, port, &polled)) pressed |= polled;
                        *ctx = before;
                    }
                    if ((pressed & kPadA) == 0) return;  // only the press counts
                    // A CPU panel has no controller; give it the second pad when it is plugged in.
                    const uint32_t own = Memory::Read32(area + kAreaController);
                    if (static_cast<int32_t>(Memory::Read32(second + kAreaController)) < 0 &&
                        static_cast<int32_t>(own) >= 0) {
                        const uint32_t port = own == 1 ? 0u : 1u;
                        const CpuContext before = *ctx;
                        const bool connected = ControllerConnected(ctx, static_cast<int>(port));
                        *ctx = before;
                        if (connected) Memory::Write32(second + kAreaController, port);
                    }
                    CyclePanelKind(ctx, task, area, second);
                    return;
                }
            }
        }
    }
    func_8068B100(ctx);
}

// The screen's own "everybody is ready" for Classic Mode with a second panel, as far as it matters here: player 1 has a
// fighter, panel 2 is closed, on its default token, in the tray or on a fighter, and no hand is holding a token.
static bool ClassicReady(uint32_t task, bool report) {
    const uint32_t first = PanelArea(task, 0);
    const uint32_t second = PanelArea(task, 1);
    if (first == 0 || second == 0) return false;
    const uint32_t kind1 = Memory::Read32(first + kAreaKind);
    const uint32_t kind2 = Memory::Read32(second + kAreaKind);
    const uint32_t state1 = Memory::Read32(first + kAreaState);
    const uint32_t state2 = Memory::Read32(second + kAreaState);
    auto holds = [](uint32_t area) {
        const uint32_t hand = Memory::Read32(area + kAreaHand);
        const uint32_t coin = Memory::Read32(area + kAreaCoin);
        const bool handHolds = hand != 0 && Memory::Contains(hand, kHandBytes) && Memory::Read32(hand + kHandCoin) != 0;
        const bool coinHeld = coin != 0 && Memory::Contains(coin, 0x20) && Memory::Read32(coin + kCoinHolder) != 0;
        return handHolds || coinHeld;
    };
    const bool one = kind1 != 0 && state1 != kNoSelectKind && !holds(first);
    const bool two = kind2 == 0 || (state2 != kNoSelectKind && !holds(second));
    if (report) {
        static uint32_t lastReport = 0xFFFFFFFFu;
        const uint32_t banner = Memory::Read32(task + kSelTaskBanner);
        const uint32_t report32 = (one ? 1u : 0u) | (two ? 2u : 0u) | (kind1 << 4) | (kind2 << 8) | (state1 << 12) |
                                  (state2 << 20) | (banner != 0 ? 0x80000000u : 0u);
        if (report32 != lastReport) {
            lastReport = report32;
            RT_LOGF(RT_TAG_HLE,
                    "classic co-op: ready check: panel 1 %s (kind %u, state 0x%02X), panel 2 %s (kind %u, state 0x%02X), banner %u, leaving %d\n",
                    one ? "ok" : "no", kind1, state1, two ? "ok" : "no", kind2, state2, banner,
                    static_cast<int32_t>(Memory::Read32(task + kSelTaskLeaving)));
        }
    }
    return one && two;
}

static void PlaySound(CpuContext* ctx, uint32_t id) {
    const uint32_t system = ReadPointer(kSoundSystemPointer, 0x20);
    if (system == 0) return;
    ctx->gpr[3] = system;
    ctx->gpr[4] = id;
    ctx->gpr[5] = 0xFFFFFFFFu;
    ctx->gpr[6] = 0;
    ctx->gpr[7] = 0;
    ctx->gpr[8] = 0xFFFFFFFFu;
    func_800742B0(ctx);
}

// After the game's own Start check: if it did not see everybody ready (the check is not written for a second panel
// that is a CPU), but Classic is ready by ClassicReady, the banner is shown and Start leaves the screen as the game's
// own does (0x8068D1E8..0x8068D318).
static void ReadyOverride(CpuContext* ctx, uint32_t task) {
    if (!ClassicReady(task, true) || static_cast<int32_t>(Memory::Read32(task + kSelTaskLeaving)) >= 0) {
        g_bannerOurs = false;
        g_gameBanner = false;
        return;
    }
    const CpuContext saved = *ctx;
    if (Memory::Read32(task + kSelTaskBanner) == 0) {
        Call(ctx, func_8069186C, task, 1);
        *ctx = saved;
        // The game's own check takes the banner down on every frame it is not ready by its own rules, so this runs
        // again at once; the sound and the log line are for the banner's appearing, not for each frame.
        if (!g_bannerOurs && g_frames - g_bannerSound >= kBannerSoundFrames) {
            PlaySound(ctx, 0x1EEC);
            *ctx = saved;
            g_bannerSound = g_frames;
            RT_LOGF(RT_TAG_HLE, "classic co-op: ready check: banner shown\n");
        }
        g_bannerOurs = true;
    }
    if (g_gameBanner) return;  // the game's own check is ready and handles Start itself
    const uint32_t panels = Memory::Read32(task + kSelTaskPanels);
    for (uint32_t i = 0; i < panels && i < 2; ++i) {
        const uint32_t area = PanelArea(task, static_cast<int>(i));
        const int32_t port = area != 0 ? static_cast<int32_t>(Memory::Read32(area + kAreaController)) : -1;
        uint32_t pressed = 0;
        if (port < 0 || !PadPoll(ctx, port, &pressed) || (pressed & kPadStart) == 0) continue;
        *ctx = saved;
        Call(ctx, func_80691C08, task);
        *ctx = saved;
        PlaySound(ctx, 1);
        *ctx = saved;
        PlaySound(ctx, 0x16);
        *ctx = saved;
        PlaySound(ctx, 1);
        *ctx = saved;
        for (uint32_t k = 0; k < panels && k < 2; ++k) {
            const uint32_t other = PanelArea(task, static_cast<int>(k));
            if (other != 0) Call(ctx, func_80696544, other);
            *ctx = saved;
        }
        ctx->gpr[3] = task;
        ctx->gpr[4] = 1;
        ctx->gpr[5] = i;
        ctx->gpr[6] = 0;
        func_80687318(ctx);
        *ctx = saved;
        RT_LOGF(RT_TAG_HLE, "classic co-op: Start on panel %u leaves the character select\n", i + 1);
        return;
    }
}

// Panel 2 becomes a human's on `port`, as Start on that controller does.
static void OpenHumanPanel(CpuContext* ctx, uint32_t task, uint32_t second, int port) {
    const CpuContext saved = *ctx;
    Memory::Write32(second + kAreaController, static_cast<uint32_t>(port));
    if (Memory::Read32(second + kAreaState) == kTrayState) {
        Call(ctx, func_80696F60, second, kNoSelectKind);  // the token leaves the tray
    }
    SetPanelKind(ctx, task, 1, kKindHuman);
    GiveCoin(ctx, second);
    *ctx = saved;
}

// The Start check of the screen (r3 task). Start on the second controller while panel 2 is not a human's: that
// player joins at once.
static void SelectStart(CpuContext* ctx) {
    const uint32_t task = ctx->gpr[3];
    // Online, the first time: player 2 is on the screen from its first frame, without anyone pressing Start. It reads
    // nothing but the game's state and the latched pads, so both devices do it on the same frame.
    if (g_openHuman && g_twoPanels && ClassicSelect() != nullptr && Memory::Contains(task, kSelTaskBytes) &&
        Memory::Read32(task + kSelTaskPanels) == 2) {
        const uint32_t first = PanelArea(task, 0);
        const uint32_t second = PanelArea(task, 1);
        if (first != 0 && second != 0) {
            if (Memory::Read32(second + kAreaKind) == static_cast<uint32_t>(kKindHuman)) {
                g_openHuman = false;
            } else if (Memory::Read32(second + kAreaHand) != 0 && Memory::Read32(second + kAreaCoin) != 0) {
                const int own = static_cast<int32_t>(Memory::Read32(first + kAreaController));
                const int port = own == 1 ? 0 : 1;
                const CpuContext before = *ctx;
                const bool connected = own >= 0 && ControllerConnected(ctx, port);
                *ctx = before;
                if (connected) {
                    OpenHumanPanel(ctx, task, second, port);
                    g_openHuman = false;
                    RT_LOGF(RT_TAG_HLE, "classic co-op: online: player 2 opened on controller port %d\n", port + 1);
                }
            }
        }
    }
    if (g_twoPanels && ClassicSelect() != nullptr && Memory::Contains(task, kSelTaskBytes) &&
        Memory::Read32(task + kSelTaskPanels) == 2) {
        const uint32_t first = PanelArea(task, 0);
        const uint32_t second = PanelArea(task, 1);
        if (first != 0 && second != 0 && Memory::Read32(second + kAreaKind) != static_cast<uint32_t>(kKindHuman)) {
            const int own = static_cast<int32_t>(Memory::Read32(first + kAreaController));
            const int port = own == 1 ? 0 : 1;
            uint32_t pressed = 0;
            if (own >= 0 && PadPoll(ctx, port, &pressed) && (pressed & kPadStart) != 0) {
                OpenHumanPanel(ctx, task, second, port);
                RT_LOGF(RT_TAG_HLE, "classic co-op: character select: player 2 joined on controller port %d\n", port + 1);
                return;
            }
        }
    }
    // Our banner stays up: the game's check, which is not ready, is not to hide it. If the game's check is ready it shows
    // the banner itself, and then it is left to handle Start as well.
    const bool classic = g_twoPanels && ClassicSelect() != nullptr && Memory::Contains(task, kSelTaskBytes) &&
                         Memory::Read32(task + kSelTaskPanels) == 2;
    const bool keepBanner = classic && !g_gameBanner && Memory::Read32(task + kSelTaskBanner) != 0 &&
                            static_cast<int32_t>(Memory::Read32(task + kSelTaskLeaving)) < 0 && ClassicReady(task, false);
    const uint32_t banner = keepBanner ? Memory::Read32(task + kSelTaskBanner) : 0;
    const int32_t leavingBefore = classic ? static_cast<int32_t>(Memory::Read32(task + kSelTaskLeaving)) : 0;
    if (keepBanner) Memory::Write32(task + kSelTaskBanner, 0);
    func_8068D144(ctx);
    if (keepBanner) {
        if (Memory::Read32(task + kSelTaskBanner) == 0) {
            Memory::Write32(task + kSelTaskBanner, banner);
        } else {
            g_gameBanner = true;  // the game's own check is ready: it shows the banner and takes Start
        }
    }
    if (classic) {
        const uint32_t result = ctx->gpr[3];
        // the game began to leave on its own: nothing to add
        if (leavingBefore < 0 && static_cast<int32_t>(Memory::Read32(task + kSelTaskLeaving)) < 0) {
            ReadyOverride(ctx, task);
        }
        ctx->gpr[3] = result;
    }
}

// Which button of a panel is at a point (r3 the panel, r4 rectangle out, r5 the point, r6 the panel's number). The top
// button (Human, CPU, N/A) is switched off by the screen for every mode but VS; for panel 2 the question is asked again
// as VS, and only that button's answer is taken.
static void PanelButton(CpuContext* ctx) {
    const CpuContext saved = *ctx;
    func_80697B08(ctx);
    if (!g_twoPanels) return;
    uint8_t* sel = ClassicSelect();
    const uint32_t area = saved.gpr[3];
    if (sel == nullptr || !Memory::Contains(area, kAreaBytes)) return;
    const uint32_t task = Memory::Read32(area + kAreaTask);
    if (task == 0 || PanelArea(task, 1) != area) return;
    // Panel 2: the screen may have answered another button (the CPU's 0x1F lies in the same place) or none. The
    // button is asked for again as VS Mode would, and its answer is taken when it is the top button.
    const uint32_t first = ctx->gpr[3];
    const uint32_t rectangle = saved.gpr[4];
    const bool keep = rectangle != 0 && Memory::Contains(rectangle, 16);
    uint8_t rectangleBefore[16] = {};
    if (keep) std::memcpy(rectangleBefore, Memory::GetPointer(rectangle, 16), 16);
    const uint8_t mode = sel[kSelMode];
    *ctx = saved;
    sel[kSelMode] = 0;
    func_80697B08(ctx);
    sel[kSelMode] = mode;
    if (ctx->gpr[3] == static_cast<uint32_t>(kButtonKind)) {
        g_badgeSeen = g_frames;
        static bool logged = false;
        if (!logged) {
            logged = true;
            RT_LOGF(RT_TAG_HLE, "classic co-op: panel 2's button is under the pointer\n");
        }
        return;
    }
    ctx->gpr[3] = first;
    if (keep) std::memcpy(Memory::GetPointer(rectangle, 16), rectangleBefore, 16);
}

// The solo menu says "(1 player)" for Classic Mode. The text on the disc stays as it is: the loaded copy is changed,
// to a sentence of the same length (the file's offsets stay valid), as 8-bit text and as 16-bit text.
static uint32_t g_soloText[2] = {0, 0};  // where the copies were changed: 8-bit, 16-bit (0: not found)
static uint32_t g_soloLast[2] = {0, 0};  // where they were the last time (the menu loads them to the same place)
static uint32_t g_soloFrame = 0;
static uint32_t g_soloInterval = 120;    // frames between looks; longer after each look that finds nothing
static uint32_t g_sceneObject = 0xFFFFFFFFu;
static bool g_sceneGameplay = false;     // the scene is a match, its intro or its result: nothing is done there
static bool g_sceneEnabled = false;

static bool SoloTextIs(uint32_t address, const std::vector<uint8_t>& text) {
    return address != 0 && Memory::Contains(address, text.size()) &&
           std::memcmp(Memory::GetPointer(address, text.size()), text.data(), text.size()) == 0;
}

static bool SoloTextPatched(uint32_t address, bool wide) { return SoloTextIs(address, SoloText(kSoloTextNew, wide)); }

// Looks for the line in memory; true when a copy is (now) changed. A look is a few tens of milliseconds, so it is made
// only in the menus, and less and less often while it finds nothing.
static bool PatchSoloText() {
    constexpr uint32_t kPage = 0x100000u;
    constexpr uint32_t kRanges[2][2] = {{0x80000000u, 0x81800000u}, {0x90000000u, 0x95000000u}};
    bool any = false;
    for (const bool wide : {false, true}) {
        uint32_t& found = g_soloText[wide ? 1 : 0];
        uint32_t& last = g_soloLast[wide ? 1 : 0];
        if (SoloTextPatched(found, wide)) {
            any = true;
            continue;
        }
        found = 0;
        const std::vector<uint8_t> from = SoloText(kSoloTextOld, wide);
        const std::vector<uint8_t> to = SoloText(kSoloTextNew, wide);
        if (SoloTextIs(last, from)) {  // where it was last time
            std::memcpy(Memory::GetPointer(last, to.size()), to.data(), to.size());
            found = last;
            any = true;
            continue;
        }
    }
    if (any) return true;  // one of the two is what the menu shows
    for (const bool wide : {false, true}) {
        uint32_t& found = g_soloText[wide ? 1 : 0];
        const std::vector<uint8_t> from = SoloText(kSoloTextOld, wide);
        const std::vector<uint8_t> to = SoloText(kSoloTextNew, wide);
        const std::boyer_moore_horspool_searcher search(from.begin(), from.end());
        for (const auto& range : kRanges) {
            for (uint32_t page = range[0]; page < range[1] && found == 0; page += kPage) {
                if (!Memory::Contains(page, kPage)) continue;
                const uint32_t size = kPage + static_cast<uint32_t>(from.size());
                const uint32_t length = Memory::Contains(page, size) ? size : kPage;
                uint8_t* bytes = Memory::GetPointer(page, length);
                const uint8_t* at = std::search(bytes, bytes + length, search);
                if (at == bytes + length) continue;
                if (!IsSoloMenuText(bytes, length, static_cast<size_t>(at - bytes), wide)) continue;
                const uint32_t address = page + static_cast<uint32_t>(at - bytes);
                std::memcpy(Memory::GetPointer(address, to.size()), to.data(), to.size());
                found = address;
                g_soloLast[wide ? 1 : 0] = address;
                any = true;
                RT_LOGF(RT_TAG_HLE, "classic co-op: solo menu text at 0x%08X now says 1-2 players\n", address);
            }
        }
    }
    return any;
}

// The scene that runs: its name is the first word of the object gfSceneManager keeps at +4.
static void NoteScene(uint32_t manager) {
    const uint32_t scene = Memory::Contains(manager + 4, 4) ? Memory::Read32(manager + 4) : 0;
    if (scene == g_sceneObject) return;
    g_sceneObject = scene;
    g_soloFrame = 0;
    g_soloInterval = 120;
    g_sceneGameplay = false;
    const uint32_t name = scene != 0 && Memory::Contains(scene, 4) ? Memory::Read32(scene) : 0;
    if (name != 0 && Memory::Contains(name, 16)) {
        const char* text = reinterpret_cast<const char*>(Memory::GetPointer(name, 16));
        g_sceneGameplay = std::strncmp(text, "scMelee", 7) == 0 || std::strncmp(text, "scIntro", 7) == 0 ||
                          std::strncmp(text, "scSimpleResult", 14) == 0;
    }
    g_sceneEnabled = LoadConfig().enabled;
}

// gfSceneManager::process, once per frame. In a match, its intro or its result (and in Break the Targets, which is
// one) nothing is done but the call; in the menus the text is looked for every two seconds, then less often.
static void SceneProcess(CpuContext* ctx) {
    ++g_frames;
    // A new online session (or none any more) starts from nothing: what an earlier session or a solo game left here is
    // not the same on both devices.
    const bool online = NetplaySession::Active();
    const uint32_t netFrame = online ? NetplaySession::GetStatus().frame : 0;
    if (online != g_wasOnline || (online && netFrame < g_lastNetFrame)) {
        g_pick = CssPick{};
        g_match = Match{};
        g_twoPanels = g_cpuPanel = g_defaultToken = false;
        g_gameBanner = g_bannerOurs = g_unplaced = false;
        g_partnerStocks = 0;
        g_playerOut = false;
        g_lastOwnLeft = g_lastPartnerLeft = -2;
        g_openHuman = false;
        g_badgeSeen = 0;
        g_onsets = OnsetTable{};
        ForgetSenses();
        RT_LOGF(RT_TAG_HLE, "classic co-op: %s: state reset\n", online ? "online session" : "offline");
    }
    g_wasOnline = online;
    g_lastNetFrame = netFrame;
    NoteScene(ctx->gpr[3]);
    if (!g_sceneGameplay && !g_match.active && g_sceneEnabled && ++g_soloFrame >= g_soloInterval) {
        g_soloFrame = 0;
        const bool found = PatchSoloText();
        g_soloInterval = found ? 600u : std::min(g_soloInterval * 2u, 1200u);
    }
    func_8002D1A0(ctx);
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
    ClassicCoop::NoteUnplaced(ctx->gpr[3]);
    func_806846E0(ctx);
    ClassicCoop::ReadSelect();
}
REGISTER_NATIVE_FUNCTION_AS(0x806846E0, ClassicCoop_SelectSave, "ClassicCoop_SelectSave");

extern "C" void ClassicCoop_SetupStage(CpuContext* ctx) {
    const CpuContext saved = *ctx;
    ClassicCoop::ClearExtraSlots(ctx);
    *ctx = saved;
    ClassicCoop::NewRun(ctx->gpr[3]);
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

extern "C" void ClassicCoop_MatchEnd(CpuContext* ctx) {
    const uint32_t rule = ctx->gpr[3];
    func_80955808(ctx);
    const CpuContext saved = *ctx;
    ClassicCoop::GrantSafetyStock(rule);
    ClassicCoop::KeepPartnerStocks(rule);
    *ctx = saved;
}
REGISTER_NATIVE_FUNCTION_AS(0x80955808, ClassicCoop_MatchEnd, "ClassicCoop_MatchEnd");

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
    const CpuContext saved = *ctx;
    ClassicCoop::DrivePartner(ctx, ai);
    *ctx = saved;
}
REGISTER_NATIVE_FUNCTION_AS(0x808FE2F8, ClassicCoop_CpuInput, "ClassicCoop_CpuInput");

extern "C" void ClassicCoop_Hitbox(CpuContext* ctx) {
    ClassicCoop::NoteAttacker(ctx->gpr[3]);
    func_80744908(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80744908, ClassicCoop_Hitbox, "ClassicCoop_Hitbox");

extern "C" void ClassicCoop_HitboxEnd(CpuContext* ctx) {
    ClassicCoop::ForgetAttacker(ctx->gpr[3]);
    func_8074437C(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8074437C, ClassicCoop_HitboxEnd, "ClassicCoop_HitboxEnd");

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

extern "C" void ClassicCoop_ShareUpdate(CpuContext* ctx) {
    ClassicCoop::ShareUpdate(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x809583EC, ClassicCoop_ShareUpdate, "ClassicCoop_ShareUpdate");

extern "C" void ClassicCoop_SetDead(CpuContext* ctx) {
    ClassicCoop::SetDead(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80816018, ClassicCoop_SetDead, "ClassicCoop_SetDead");

extern "C" void ClassicCoop_StageCamera(CpuContext* ctx) {
    ClassicCoop::StageCamera(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8092CC9C, ClassicCoop_StageCamera, "ClassicCoop_StageCamera");

extern "C" void ClassicCoop_PanelClick(CpuContext* ctx) {
    ClassicCoop::PanelClick(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8068B100, ClassicCoop_PanelClick, "ClassicCoop_PanelClick");

extern "C" void ClassicCoop_SelectStart(CpuContext* ctx) {
    ClassicCoop::SelectStart(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8068D144, ClassicCoop_SelectStart, "ClassicCoop_SelectStart");

extern "C" void ClassicCoop_PanelButton(CpuContext* ctx) {
    ClassicCoop::PanelButton(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x80697B08, ClassicCoop_PanelButton, "ClassicCoop_PanelButton");

extern "C" void ClassicCoop_SceneProcess(CpuContext* ctx) {
    ClassicCoop::SceneProcess(ctx);
}
REGISTER_NATIVE_FUNCTION_AS(0x8002D1A0, ClassicCoop_SceneProcess, "ClassicCoop_SceneProcess");
