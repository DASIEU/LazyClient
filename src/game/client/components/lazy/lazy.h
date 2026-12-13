#ifndef GAME_CLIENT_COMPONENTS_LAZY_LAZY_H
#define GAME_CLIENT_COMPONENTS_LAZY_LAZY_H

#include <base/types.h>
#include <base/net.h>

#include <engine/client/enums.h>
#include <engine/console.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>
#include <game/gamecore.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class CCollision;
class IHttpRequest;

// Every HUD group that the editor can move. Keep this list in sync with
// s_aHudModuleDefs in lazy.cpp.
enum EHudModule
{
	HUD_MODULE_HEALTH_AMMO = 0,
	HUD_MODULE_PLAYER_STATE,
	HUD_MODULE_SPECTATOR_COUNT,
	HUD_MODULE_MOVEMENT_INFO,
	HUD_MODULE_DDRACE_EFFECTS,
	HUD_MODULE_SPECTATOR_HUD,
	HUD_MODULE_GAME_TIMER,
	HUD_MODULE_PAUSE_NOTIFICATION,
	HUD_MODULE_SUDDEN_DEATH,
	HUD_MODULE_SCORE_HUD,
	HUD_MODULE_DUMMY_ACTIONS,
	HUD_MODULE_WARMUP_TIMER,
	HUD_MODULE_TEXT_INFO,
	HUD_MODULE_LOCAL_TIME,
	HUD_MODULE_CONNECTION_WARNING,
	HUD_MODULE_TEAM_BALANCE,
	HUD_MODULE_VOTING,
	HUD_MODULE_RECORD,
	HUD_MODULE_CENTER_LINES,
	HUD_MODULE_STATUS_BAR,
	HUD_MODULE_TELEMETRY,
	HUD_MODULE_SWAP_TIMERS,
	HUD_MODULE_ZERO_GRAV_WARNING,
	HUD_MODULE_ZERO_GRAV_STATUS,
	HUD_MODULE_FROZEN_TEE_HUD,
	HUD_MODULE_FROZEN_TEXT,
	HUD_MODULE_LAST_NOTIFY,
	HUD_MODULE_COUNT,
};

// Which client a HUD module originally comes from. Used by the HUD editor
// filter so overlapping module outlines can be hidden while editing.
enum EHudModuleSource
{
	HUD_SOURCE_DDNET = 0,
	HUD_SOURCE_TATER,
	HUD_SOURCE_LAZY,
	HUD_SOURCE_COUNT,
};

class CLazyClient : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }

	void OnConsoleInit() override;
	void OnReset() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnNewSnapshot() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnUpdate() override;
	void OnRender() override;

	// Client identification
	void ApplyClientTypeToColor(int &ColorBody, int &ColorFeet) const;
	int ClientType(int ClientId) const;
	IGraphics::CTextureHandle ClientIcon(int Type) const;
	IGraphics::CTextureHandle DevIconTexture() const;
	void RenderClientIcon(int Type, vec2 Pos, float Size, float Alpha) const;

	// Input modes
	float InputOffsetTicks() const;
	bool ApplyInputToOthers() const;
	bool InputModeActive() const;
	bool HasInputLead() const;

	// Snap tap
	void ResetSnapTap(int Dummy);
	void OnMovementKey(bool Left, bool Pressed);
	int ResolveMovementDirection(int Dummy, bool LeftPressed, bool RightPressed, bool ConsumePending);

	// Gores mode
	void UpdateGoresMode();
	void OnFireInput(int Pressed, bool Changed);
	void OnWeaponSelectInput();
	void BindGunKey();
	void BindZeroGravKey();
	void BindZoomKey(bool ZoomIn);

	// Antiping
	void UpdateAntiping();

	// Auto team lock
	void OnChatMessage(int ClientId, int Team, const char *pMessage);
	void LockTeamNow();

	// Team save/load (/st and /lt)
	bool ChatDoTeamSave(const char *pInput);
	// Chat triggers (/r, auto GG, auto greeting)
	bool ChatDoReply(const char *pInput);

	// Team invites
	static constexpr const char *INVITES_FILE = "lazy_invites.txt";

	// Aspect ratio
	bool AspectConfirmActive() const { return m_AspectConfirm; }
	int AspectSecondsLeft() const;
	void KeepAspect();
	void RevertAspect();

	// HUD editor
	struct SHudModuleState
	{
		int m_OffsetX = 0;
		int m_OffsetY = 0;
		bool m_Hidden = false;
	};
	bool BeginHudModule(int ModuleId);
	void EndHudModule();
	bool HudModuleHidden(int ModuleId) const;
	bool HudEditorActive() const { return m_HudEditorActive; }
	void OpenHudEditor();
	void CloseHudEditor(bool Save);
	void ResetHudLayout();
	void RenderHudEditor();

	// Auto password
	struct SPasswordEntry
	{
		char m_aServer[64] = {};
		char m_aUsername[96] = {};
		char m_aPassword[128] = {};
		char m_aCommand[160] = {};
	};
	static constexpr const char *PASSWORDS_FILE = "lazy_passwords.txt";
	void ReloadPasswords(bool Force = false);
	const std::vector<SPasswordEntry> &PasswordEntries() const { return m_PasswordEntries; }
	void AddPasswordEntry();
	void RemovePasswordEntry(int Index);
	void UpdatePasswordEntry(int Index, const SPasswordEntry &Entry);
	void SavePasswords();
	void SendAutoPasswordNow();

private:
	static void ConGunFire(IConsole::IResult *pResult, void *pUserData);
	void BindGunKeyForced();
	void RestoreGunKey();
	void RestoreStaleGunKeyBind();
	static void ConZeroGravForced(IConsole::IResult *pResult, void *pUserData);
	void BindZeroGravKeyForced();
	void RestoreZeroGravKey();
	void RestoreStaleZeroGravKeyBind();
	static void ConZoomIn(IConsole::IResult *pResult, void *pUserData);
	static void ConZoomOut(IConsole::IResult *pResult, void *pUserData);
	static void ConTeamLock(IConsole::IResult *pResult, void *pUserData);
	static void ConInviteApprove(IConsole::IResult *pResult, void *pUserData);
	static void ConInviteAsk(IConsole::IResult *pResult, void *pUserData);
	static void ConInviteDeny(IConsole::IResult *pResult, void *pUserData);
	void ZoomByConfiguredStep(bool ZoomIn);
	void BindZoomKeyForced(int Index);
	void RestoreZoomKey(int Index);
	void RestoreStaleZoomKeyBind(int Index);
	void UpdateZoomKeyBinds();

	// Gores mode
	bool m_GoresHeavyWeapon = false;
	bool m_GoresAttacking = false;
	bool m_GoresFireHeld = false;
	bool m_GoresInjectedFire = false;
	bool m_GoresInitialized = false;
	int m_GoresAttackStage = 0;
	int64_t m_GoresAttackEnd = 0; // hammer-select deadline, then switch-back deadline
	int64_t m_GoresWeaponSelectUntil = 0;
	int m_GoresForcedWeapon = 0;
	bool m_GunKeyHeld = false;
	bool m_GoresKeyBound = false;
	bool m_GoresWasEnabled = false;
	int m_GoresBoundKey = 0;
	char m_aGoresPrevBind[256] = {};

	// Better zooming
	bool m_ZoomKeysInitialized = false;
	bool m_aZoomKeyBound[2] = {};
	int m_aZoomBoundKey[2] = {};
	char m_aZoomPrevBind[2][128] = {};

	// Snap tap
	int m_aSnapApplied[NUM_DUMMIES] = {};
	int m_aSnapLastPressed[NUM_DUMMIES] = {};
	int64_t m_aSnapLastPressedTime[NUM_DUMMIES] = {};
	// Direction of a tap that was released before a tick could sample it.
	int m_aSnapPending[NUM_DUMMIES] = {};

	// Auto margin
	float m_CheckTimer = 0.0f;
	float m_LatestPing = -1.0f;
	float m_IntervalPingSum = 0.0f;
	int m_IntervalPingSamples = 0;
	float m_IntervalMinPing = -1.0f;
	float m_IntervalPeakPing = -1.0f;
	float m_SmoothedPing = -1.0f;
	float m_SmoothedJitter = 0.0f;
	bool m_HighPing = false;
	bool m_WasAutoMarginEnabled = false;
	int m_SavedMargin = -1;

	// Swap request timer
	struct SSwapTimerEntry
	{
		char m_aFrom[MAX_NAME_LENGTH];
		char m_aTo[MAX_NAME_LENGTH];
		int64_t m_Deadline;
	};
	std::vector<SSwapTimerEntry> m_SwapTimers;
	void ResetSwapTimers();
	void HandleSwapChatMessage(const char *pMessage);
	void AddOrRefreshSwapTimer(const char *pFrom, const char *pTo, int Seconds);
	void RemoveSwapTimer(const char *pA, const char *pB);
	int ClientIdByName(const char *pName) const;
	bool IsLocalName(const char *pName) const;
	bool IsNameInLocalTeam(const char *pName) const;
	void RenderSwapTimers();

	// Telemetry
	static constexpr int TELEMETRY_FRAME_SAMPLES = 4096;
	static constexpr int TELEMETRY_LOSS_SAMPLES = 5;
	float m_aTelemetryFrameTimes[TELEMETRY_FRAME_SAMPLES] = {};
	float m_aTelemetrySorted[TELEMETRY_FRAME_SAMPLES] = {};
	int m_TelemetryFrameCount = 0;
	int m_TelemetryFrameNext = 0;
	float m_TelemetryStatsTimer = 0.0f;
	float m_TelemetryFpsAvg = 0.0f;
	float m_TelemetryFps1Pct = 0.0f;
	float m_TelemetryFps01Pct = 0.0f;
	float m_TelemetryPing = 0.0f;
	float m_TelemetryJitter = 0.0f;
	float m_TelemetryLastPing = -1.0f;
	float m_TelemetryPacketLoss = 0.0f;
	int m_TelemetrySnapshots = 0;
	float m_TelemetrySnapshotRate = 0.0f;
	uint64_t m_TelemetryPrevRecvVital = 0;
	uint64_t m_TelemetryPrevLostVital = 0;
	uint64_t m_TelemetryPrevResend = 0;
	uint64_t m_aTelemetryLossRecv[TELEMETRY_LOSS_SAMPLES] = {};
	uint64_t m_aTelemetryLossLost[TELEMETRY_LOSS_SAMPLES] = {};
	int m_TelemetryLossIndex = 0;

	// Antipiping
	float m_AntipingSmoothedPing = -1.0f;

	// Auto team lock
	// The client never receives the server's per-team lock flag (SetTeamLock is
	// server-side only), so the state is inferred from the team chat messages
	// the server sends on /lock and /unlock, and from our own join. The locked
	// flag is a latched boolean: it stays set until the team changes, disbands or
	// we are removed from it, and it stops us from sending /lock redundantly.
	int m_AutoTeamLockTeam = -1;
	bool m_AutoTeamLockPending = false;
	int64_t m_AutoTeamLockDeadline = 0;
	bool m_AutoTeamLockLocked = false;
	void ResetAutoTeamLockState();
	void UpdateAutoTeamLock();
	int CurrentDDRaceTeam() const;

	// Auto kill while frozen
	int m_AutoKillTeam = -1;
	float m_AutoKillSeconds = 0.0f;
	bool m_AutoKillFired = false;
	bool m_AutoKillHasPos = false;
	vec2 m_AutoKillAnchorPos = vec2(0.0f, 0.0f);
	void ResetAutoKillState();
	void UpdateAutoKill();

	// Chat triggers
	bool m_AutoGGArmed = false;
	void UpdateAutoGG();
	char m_aLastWhisperName[MAX_NAME_LENGTH] = {};
	std::unordered_map<std::string, int64_t> m_AutoHiCooldowns;
	void HandleAutoHi(int ClientId, int Team, const char *pMessage);

	// Auto password
	std::vector<SPasswordEntry> m_PasswordEntries;
	bool m_PasswordsLoaded = false;
	bool m_AutoPasswordAttempted = false;
	bool m_AutoPasswordAuthenticated = false;
	bool m_AutoPasswordPrompted = false;
	bool m_HasAutoPasswordServer = false;
	NETADDR m_AutoPasswordServer = {};
	int64_t m_AutoPasswordDeadline = 0;
	void UpdateAutoPassword();
	void HandleAutoPasswordMessage(const char *pMessage);
	void EnsureAutoPasswordServer();
	bool MatchPasswordEntry(SPasswordEntry *pOut) const;
	void BuildLoginCommand(const SPasswordEntry &Entry, char *pOut, int OutSize) const;

	// Team save/load (/st and /lt)
	static constexpr int TEAM_LOAD_CONFIRM_SECONDS = 30;
	int m_TeamSaveTeam = -1;
	char m_aaTeamSaveNames[MAX_CLIENTS][MAX_NAME_LENGTH] = {};
	int m_NumTeamSaveNames = 0;
	bool m_TeamLoadPending = false;
	int64_t m_TeamLoadConfirmUntil = 0;
	std::vector<std::string> m_TeamLoadCommands;
	int64_t m_TeamLoadNextSend = 0;
	void SaveTeamNow();
	void StartTeamLoad();
	void RunTeamLoad(bool Kill);
	void QueueTeamLoadCommand(const char *pCommand);
	void UpdateTeamLoadQueue();

	// Team invites via whispers
	void HandleTeamInvite(int ClientId, const char *pMessage);
	void AddInviteEntry(const char *pStatus, const char *pName);
	int InviteStatus(const char *pName) const;

	// Aspect ratio
	bool m_AspectSeeded = false;
	bool m_AspectConfirm = false;
	int64_t m_AspectDeadline = 0;
	int m_AspectLastWidth = 0;
	int m_AspectLastHeight = 0;
	int m_AspectPrevWidth = 0;
	int m_AspectPrevHeight = 0;

	// HUD editor
	static constexpr int HUD_SCREEN_STACK_SIZE = 16;
	struct SHudSavedScreen
	{
		vec2 m_TopLeft = vec2(0.0f, 0.0f);
		vec2 m_BottomRight = vec2(0.0f, 0.0f);
	};
	SHudModuleState m_aHudModules[HUD_MODULE_COUNT];
	SHudModuleState m_aHudEditorBackup[HUD_MODULE_COUNT];
	unsigned int m_aHudEditorColorBackup[6] = {};
	CUIRect m_aHudModuleRects[HUD_MODULE_COUNT] = {};
	SHudSavedScreen m_aHudScreenStack[HUD_SCREEN_STACK_SIZE];
	int m_HudScreenStackDepth = 0;
	bool m_HudLayoutLoaded = false;
	bool m_HudEditorActive = false;
	bool m_HudEditorMenuWasActive = false;
	int m_HudEditorDragging = -1;
	vec2 m_HudEditorDragLast = vec2(0.0f, 0.0f);
	int m_HudEditorSettings = -1;
	bool m_HudEditorConfirm = false;
	int m_HudEditorFilter = -1; // -1 = all clients, otherwise an EHudModuleSource
	bool m_HudEditorFilterCollapsed = false;
	bool m_HudEditorHelpVisible = true;
	void LoadHudLayout();
	void SaveHudLayout();
	static void ConHudEditor(IConsole::IResult *pResult, void *pUserData);
	static void ConHudReset(IConsole::IResult *pResult, void *pUserData);

	// Client identification
	bool UseDevIcon() const;
	int m_aClientTypes[MAX_CLIENTS] = {};
	mutable IGraphics::CTextureHandle m_DevIconTexture;
	bool m_ClientLogosInitialized = false;
	bool m_WasClientLogosEnabled = false;
	std::shared_ptr<IHttpRequest> m_pBestClientListTask;
	int64_t m_BestClientListNextFetch = 0;
	bool m_BestClientListFetchPending = false;
	bool m_BestClientListWanted = false;
	bool m_BestClientListLoaded = false;
	int m_BestClientListPlayerCount = -1;
	std::unordered_map<std::string, std::unordered_set<std::string>> m_BestClientPlayers;

	// Hooked freeze predictor
	static constexpr int ZERO_GRAV_HISTORY_SIZE = 100; // 5 s at the 0.05 s check interval
	float m_ZeroGravCheckTimer = 0.0f;
	bool m_ZeroGravWarning = false;
	float m_ZeroGravSeconds = 0.0f;
	float m_ZeroGravWarningHideTimer = 0.0f;
	int m_ZeroGravFastChecks = 0;
	int m_ZeroGravSpeedrunCooldown = 0;
	int m_ZeroGravMissedChecks = 0;
	vec2 m_ZeroGravHookPos = vec2(0.0f, 0.0f);
	bool m_ZeroGravHasHookPos = false;
	vec2 m_aZeroGravHistory[ZERO_GRAV_HISTORY_SIZE] = {};
	int m_ZeroGravHistoryCount = 0;
	int m_ZeroGravHistoryNext = 0;
	int m_ZeroGravTarget = -1;

	// Forced mode is only a toggle for the ordinary predictor.
	bool m_ZeroGravForcedEnabled = false;
	bool m_ZeroGravForcedStatusOn = false;
	float m_ZeroGravForcedStatusUntil = 0.0f;
	bool m_ZeroGravForcedBindHeld = false;
	bool m_ZeroGravKeyInitialized = false;
	bool m_ZeroGravWasForced = false;
	bool m_ZeroGravKeyBound = false;
	int m_ZeroGravBoundKey = 0;
	char m_aZeroGravPrevBind[256] = {};

	void ResetAutoMarginState();
	void UpdateAutoMargin();
	void ApplyAspect(int Width, int Height);
	void UpdateAspectConfirm();
	void UpdateClientTypes();
	void UpdateClientLogoState();
	void UpdateBestClientList();
	void FinishBestClientList();
	void ResetBestClientList();
	void ResetTelemetry();
	void UpdateTelemetry();
	void RenderTelemetry();
	int FindZeroGravityTarget() const;
	void ClearZeroGravityWarning(bool Immediate);
	void UpdateZeroGravityWarningHideTimer();
	void ResetZeroGravityTracking();
	void ToggleForcedZeroGravity();
	float SimulateZeroGravityFreeze(const CCharacterCore &Core, int Hook, int Direction, int Jump, bool SnapshotHooked, vec2 SnapshotHookPos) const;
	bool AnyForcedZeroGravityBindKeyPressed() const;
	void UpdateZeroGravityPredictor();
	bool PathHitsFreeze(CCollision *pCollision, vec2 PrevPos, vec2 Pos) const;
	void RenderZeroGravityWarning();
	void RenderZeroGravityForcedStatus();

	// Tee hitbox overlay
	void RenderHitboxes();

	// Dynamic aim warmup
	static void ConWarmup(IConsole::IResult *pResult, void *pUserData);
	static void ConWarmupHost(IConsole::IResult *pResult, void *pUserData);

public:
	void HostWarmupMap();

private:
	void RenderWarmup();
	void ResetWarmupTarget();
	void ResetWarmupStats();
	void FinishWarmupTask(bool Success);
	void AdvanceWarmupMode();
	int WarmupMode() const;
	int WarmupDummyId() const;
	float WarmupRadius() const;
	float WarmupLifetime() const;
	bool m_WarmupWasActive = false;
	bool m_WarmupTargetValid = false;
	int m_WarmupLastMode = -1;
	vec2 m_WarmupTargetPos = vec2(0.0f, 0.0f);
	vec2 m_WarmupTargetVel = vec2(0.0f, 0.0f);
	float m_WarmupTargetAge = 0.0f;
	int m_WarmupHits = 0;
	int m_WarmupMisses = 0;
	int m_WarmupStreak = 0;
	int m_WarmupBestStreak = 0;
	float m_WarmupReactionSum = 0.0f;
	int m_WarmupReactionCount = 0;
};

#endif
