#include "ConductorSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "CriWareApi.h"
#include "Atom/AtomCueSheet.h"
#include "Atom/AtomCueSheetResource.h"

bool UConductorSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UConductorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Warning, TEXT("Conductor: Initialize"));
}

void UConductorSubsystem::Deinitialize()
{
	Stop();
	UE_LOG(LogTemp, Warning, TEXT("Conductor: Deinitialize"));
	Super::Deinitialize();
}

TStatId UConductorSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UConductorSubsystem, STATGROUP_Tickables);
}

void UConductorSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	switch (State)
	{
	case EConductorState::Loading:
		if (PendingCueSheet && PendingCueSheet->IsLoaded())
		{
			StartPlayback();
		}
		break;
	case EConductorState::Starting:
	case EConductorState::Playing:
		UpdatePlayback(DeltaTime);
		break;
	default:
		break;
	}
}

void UConductorSubsystem::SayHello()
{
	UE_LOG(LogTemp, Warning, TEXT("Conductor: Hello"));
}

void UConductorSubsystem::Play(UAtomCueSheet* CueSheet, int32 CueId)
{
	Stop();

	if (!CueSheet)
	{
		UE_LOG(LogTemp, Error, TEXT("Conductor: Play failed - CueSheet is null"));
		return;
	}

	PendingCueSheet = CueSheet;
	PendingCueId = CueId;

	if (!CueSheet->IsLoaded())
	{
		CueSheet->RetainResource(); // 非同期ロード開始
		bRetainedCueSheet = true;
	}

	State = EConductorState::Loading;
	UE_LOG(LogTemp, Warning, TEXT("Conductor: Play requested (CueId=%d), waiting for load"), CueId);
}

void UConductorSubsystem::StartPlayback()
{
	// プラグイン内部と同じ手順でACBハンドルを取り出す
	auto Resource = PendingCueSheet->AtomResource.GetResource();
	FAtomCueSheetResource* CueSheetResource = nullptr;
	if (Resource)
	{
		CueSheetResource = Resource->GetCueSheetResource();
	}
	if (!CueSheetResource)
	{
		UE_LOG(LogTemp, Error, TEXT("Conductor: CueSheetResource not available"));
		Stop();
		return;
	}

	CriAtomExAcbHn Acb = CueSheetResource->GetNativeHandle();
	if (Acb == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Conductor: ACB handle is null"));
		Stop();
		return;
	}

	// この曲専用のボイスプール(音を鳴らす枠)を作る。番号はプラグインと被らない値にする
	constexpr uint32 ConductorVoicePoolId = 9001;
	if (VoicePool == nullptr)
	{
		CriAtomExStandardVoicePoolConfig PoolConfig;
		criAtomExVoicePool_SetDefaultConfigForStandardVoicePool(&PoolConfig);
		PoolConfig.identifier = ConductorVoicePoolId;
		PoolConfig.num_voices = 2;
		PoolConfig.player_config.max_channels = 2;
		PoolConfig.player_config.max_sampling_rate = 48000;
		PoolConfig.player_config.streaming_flag = CRI_FALSE;
		VoicePool = FCriWareApi::criAtomExVoicePool_AllocateStandardVoicePool(&PoolConfig, nullptr, 0);
		if (VoicePool == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Conductor: voice pool allocation failed"));
			Stop();
			return;
		}
	}

	// 自分専用のAtomExプレーヤーを作る
	CriAtomExPlayerConfig Config;
	criAtomExPlayer_SetDefaultConfig(&Config);
	CriAtomExPlayerHn Player = FCriWareApi::criAtomExPlayer_Create(&Config, nullptr, 0);
	if (Player == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Conductor: criAtomExPlayer_Create failed"));
		Stop();
		return;
	}

	FCriWareApi::criAtomExPlayer_SetVoicePoolIdentifier(Player, ConductorVoicePoolId);
	FCriWareApi::criAtomExPlayer_SetCueId(Player, Acb, static_cast<CriAtomExCueId>(PendingCueId));
	const CriAtomExPlaybackId Id = FCriWareApi::criAtomExPlayer_Start(Player);
	if (Id == CRIATOMEX_INVALID_PLAYBACK_ID)
	{
		UE_LOG(LogTemp, Error, TEXT("Conductor: criAtomExPlayer_Start failed"));
		FCriWareApi::criAtomExPlayer_Destroy(Player);
		Stop();
		return;
	}

	ExPlayer = Player;
	PlaybackId = Id;
	State = EConductorState::Starting;
	UE_LOG(LogTemp, Warning, TEXT("Conductor: started (PlaybackId=%u)"), PlaybackId);
}

void UConductorSubsystem::UpdatePlayback(float DeltaTime)
{
	const CriAtomExPlaybackStatus Status = FCriWareApi::criAtomExPlayback_GetStatus(PlaybackId);
	if (Status == CRIATOMEXPLAYBACK_STATUS_REMOVED)
	{
		UE_LOG(LogTemp, Warning, TEXT("Conductor: playback removed (finished)"));
		Stop();
		return;
	}
	if (Status != CRIATOMEXPLAYBACK_STATUS_PLAYING)
	{
		return; // 準備中は待つ
	}

	CriSint64 Samples = 0;
	CriSint32 Rate = 0;
	if (!FCriWareApi::criAtomExPlayback_GetNumPlayedSamples(PlaybackId, &Samples, &Rate) || Rate <= 0)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds(); // 実時間(秒)
	AudioTime = static_cast<double>(Samples) / static_cast<double>(Rate);

	const double PrevSmoothed = SmoothedTime;
	if (State != EConductorState::Playing)
	{
		// 最初の1回目: そのまま採用する
		SmoothedTime = AudioTime;
	}
	else
	{
		// 実時間の経過ぶん進めた予測値と、音声の値との差を少しずつ埋める
		const double Estimated = SmoothedTime + (Now - LastRealTime);
		const double Error = AudioTime - Estimated;
		if (FMath::Abs(Error) > 0.05)
		{
			SmoothedTime = AudioTime; // 大きくずれたら一気に合わせる
		}
		else
		{
			SmoothedTime = Estimated + Error * 0.1;
		}
	}
	LastRealTime = Now;
	State = EConductorState::Playing;
	SongTime = SmoothedTime;

	// 確認用ログ: 最初の60フレームは毎フレーム、その後は60フレームに1回
	++LogFrameCounter;
	if (LogFrameCounter <= 60 || LogFrameCounter % 60 == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Conductor: frame=%d dt_ms=%.2f raw=%.4f smooth=%.4f diff_ms=%.2f step_ms=%.2f"),
			LogFrameCounter, DeltaTime * 1000.0,
			AudioTime, SmoothedTime, (SmoothedTime - AudioTime) * 1000.0,
			(SmoothedTime - PrevSmoothed) * 1000.0);
	}
}

void UConductorSubsystem::Stop()
{
	if (PlaybackId != CRIATOMEX_INVALID_PLAYBACK_ID)
	{
		FCriWareApi::criAtomExPlayback_Stop(PlaybackId);
		PlaybackId = CRIATOMEX_INVALID_PLAYBACK_ID;
	}
	if (ExPlayer)
	{
		FCriWareApi::criAtomExPlayer_Destroy(ExPlayer);
		ExPlayer = nullptr;
	}
	if (VoicePool)
	{
		FCriWareApi::criAtomExVoicePool_Free(VoicePool);
		VoicePool = nullptr;
	}
	if (PendingCueSheet && bRetainedCueSheet)
	{
		PendingCueSheet->ReleaseResource();
	}
	bRetainedCueSheet = false;
	PendingCueSheet = nullptr;
	State = EConductorState::Idle;
	SongTime = 0.0;
	SmoothedTime = 0.0;
	LastRealTime = 0.0;
	LastSamples = 0;
	LogFrameCounter = 0;
}

double UConductorSubsystem::GetSongTime() const
{
	return SongTime;
}