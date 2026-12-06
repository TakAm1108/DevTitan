#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ConductorSubsystem.generated.h"

class UAtomCueSheet;
struct CriAtomExPlayerTag; // CRIWAREのプレーヤー(中身は.cppでだけ使う)
struct CriAtomExVoicePoolTag;

enum class EConductorState : uint8
{
	Idle,     // 何もしていない
	Loading,  // Cue Sheetの読み込み待ち
	Starting, // 再生を始めた。PLAYINGになるのを待っている
	Playing   // 再生中(時刻が取れる)
};

UCLASS()
class PROJTITAN_API UConductorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// 毎フレーム呼ばれる
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintCallable, Category = "Conductor")
	void SayHello();

	UFUNCTION(BlueprintCallable, Category = "Conductor")
	void Play(UAtomCueSheet* CueSheet, int32 CueId);

	UFUNCTION(BlueprintCallable, Category = "Conductor")
	void Stop();

	// 曲の現在時刻(秒)。再生中でなければ0
	UFUNCTION(BlueprintPure, Category = "Conductor")
	double GetSongTime() const;

private:
	void StartPlayback();
	void UpdatePlayback(float DeltaTime);

	EConductorState State = EConductorState::Idle;

	// 読み込み完了まで保持するCue Sheet(GCに消されないようUPROPERTY)
	UPROPERTY()
	TObjectPtr<UAtomCueSheet> PendingCueSheet;
	int32 PendingCueId = 0;
	bool bRetainedCueSheet = false;

	CriAtomExPlayerTag* ExPlayer = nullptr;
	CriAtomExVoicePoolTag* VoicePool = nullptr;
	uint32 PlaybackId = 0xFFFFFFFF; // 無効値

	double SongTime = 0.0;
	double AudioTime = 0.0;
	double SmoothedTime = 0.0;
	double LastRealTime = 0.0;
	int64 LastSamples = 0;
	int32 LogFrameCounter = 0;
};