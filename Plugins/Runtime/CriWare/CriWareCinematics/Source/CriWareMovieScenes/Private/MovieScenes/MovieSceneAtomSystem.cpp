/****************************************************************************
 *
 * CRI Middleware SDK
 *
 * Copyright (c) 2021 CRI Middleware Co., Ltd.
 *
 * Library  : CRIWARE plugin for Unreal Engine 4
 * Module   : CriWareMovieScene
 * File     : MovieSceneAtomSystem.cpp
 *
 ****************************************************************************/

#include "MovieSceneAtomSystem.h"

#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "EntitySystem/BuiltInComponentTypes.h"
#include "EntitySystem/MovieSceneSequenceInstance.h"
#include "Evaluation/PreAnimatedState/MovieScenePreAnimatedObjectStorage.h"
#include "Evaluation/PreAnimatedState/MovieScenePreAnimatedStateStorage.h"
#include "Evaluation/PreAnimatedState/MovieScenePreAnimatedStorageID.inl"
#include "GameFramework/WorldSettings.h"
#include "IMovieScenePlayer.h"
#include "MovieScene.h"
#include "Decorations/MovieSceneScalingAnchors.h"
#include "Decorations/MovieSceneSectionAnchorsDecoration.h"
#include "MovieSceneTracksComponentTypes.h"

#include "Atom/AtomRuntimeManager.h"
#include "Atom/AtomRuntime.h"
#include "Atom/AtomComponent.h"
#include "Atom/AtomSoundBase.h"
#include "Atom/AtomSoundSimple.h"
#include "Atom/AtomAttenuation.h"
#include "Atom/Interfaces/IAtomComponentExtension.h"

#include "MovieSceneAtomSection.h"
#include "MovieSceneAtomTrack.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MovieSceneAtomSystem)

DECLARE_CYCLE_STAT(TEXT("Atom System Evaluate"), MovieSceneEval_AtomTasks, STATGROUP_MovieSceneECS);

static float MaxSequenceAtomDesyncToleranceCVar = 0.5f;
FAutoConsoleVariableRef CVarMaxSequenceAtomDesyncTolerance(
	TEXT("Sequencer.Atom.MaxDesyncTolerance"),
	MaxSequenceAtomDesyncToleranceCVar,
	TEXT("Controls how many seconds an Atom audio track can be out of sync in a Sequence before we attempt a time correction.\n"),
	ECVF_Default);

static bool bIgnoreAtomSyncDuringWorldTimeDilationCVar = true;
FAutoConsoleVariableRef CVarIgnoreAtomSyncDuringWorldTimeDilation(
	TEXT("Sequencer.Atom.IgnoreAudioSyncDuringWorldTimeDilation"),
	bIgnoreAtomSyncDuringWorldTimeDilationCVar,
	TEXT("Ignore correcting audio if there is world time dilation.\n"),
	ECVF_Default);

static int32 UseAtomClockForSequencerDesyncCVar = 0;
FAutoConsoleVariableRef CVaUseAtomClockForSequencerDesync(
	TEXT("Sequencer.Atom.UseAtomClockForAudioDesync"),
	UseAtomClockForSequencerDesyncCVar,
	TEXT("When set to 1, we will use the Atom render thread directly to query whether audio has went out of sync with the sequence.\n"),
	ECVF_Default);

static bool bPlayAtomWhenPlaybackJumps = false;
FAutoConsoleVariableRef CVarPlayAtomWhenPlaybackJumps(
	TEXT("Sequencer.Atom.PlayAudioWhenPlaybackJumps"),
	bPlayAtomWhenPlaybackJumps,
	TEXT("Play audio when playback jumps.\n"),
	ECVF_Default);

static bool bUseTimeDilationToAdjustAtomPlayDurationCVar = true;
FAutoConsoleVariableRef CVarUseTimeDilationToAdjustAtomPlayDuration(
	TEXT("Sequencer.Atom.UseTimeDilationToAdjustPlayDuration"),
	bUseTimeDilationToAdjustAtomPlayDurationCVar,
	TEXT("Use the effective time dilation to scale the current time of audio.\n"),
	ECVF_Default);

static int32 AtomScrubWidthMillisecondsCVar = 80;
FAutoConsoleVariableRef CVarAtomScrubWidthMilliseconds(
	TEXT("Sequencer.Atom.ScrubWidthMilliseconds"),
	AtomScrubWidthMillisecondsCVar,
	TEXT("The time-width of grains (in milliseconds) while scrubbing an audio track.\n"),
	ECVF_Default);

static bool bEnableAtomGranularScrubbingCVar = true;
FAutoConsoleVariableRef CVarEnableAtomGranularScrubbing(
	TEXT("Sequencer.Atom.EnableGranularScrubbing"),
	bEnableAtomGranularScrubbingCVar,
	TEXT("Whether or not to use granular scrubbing.\n"),
	ECVF_Default);

static bool bEnableAtomGranularScrubbingWhileStationaryCVar = true;
FAutoConsoleVariableRef CVarEnableAtomGranularScrubbingWhileStationary(
	TEXT("Sequencer.Atom.EnableGranularScrubbingWhileStationary"),
	bEnableAtomGranularScrubbingWhileStationaryCVar,
	TEXT("Whether or not to use granular scrubbing while holding the playhead still.\n"),
	ECVF_Default);

namespace AtomMovieSceneHelpers
{
	static float GetSoundDuration(UAtomSoundBase* Sound)
	{
		if (Sound)
		{
			if (Sound->IsProcedurallyGenerated() || !Sound->IsOneShot())
			{
				return ATOM_INDEFINITELY_LOOPING_DURATION;
			}
			else
			{
				return FMath::Max(0.0f, Sound->GetDuration());
			}
		}
		return 0.0f;
	}
}

namespace UE::MovieScene
{
	enum class EPreAnimatedAtomStateType
	{
		/** Pre-animated state manages the lifespan of the Atom component */
		AtomComponentLifespan,
		/** Pre-animated state manages whether the Atom component is playing */
		AudioPlaying
	};

	template<typename BaseTraits>
	struct FPreAnimatedAtomStateTraits : BaseTraits
	{
		using KeyType = FObjectKey;
		using StorageType = EPreAnimatedAtomStateType;

		EPreAnimatedAtomStateType CachePreAnimatedValue(FObjectKey InKey)
		{
			check(false);
			return EPreAnimatedAtomStateType::AtomComponentLifespan;
		}

		void RestorePreAnimatedValue(FObjectKey InKey, EPreAnimatedAtomStateType InStateType, const FRestoreStateParams& Params)
		{
			if (UAtomComponent* AtomComponent = Cast<UAtomComponent>(InKey.ResolveObjectPtr()))
			{
				switch (InStateType)
				{
				case EPreAnimatedAtomStateType::AudioPlaying:
					AtomComponent->Stop();
					break;
				case EPreAnimatedAtomStateType::AtomComponentLifespan:
					AtomComponent->DestroyComponent();
					break;
				}
			}
		}
	};

	using FPreAnimatedBoundObjectAtomStateTraits = FPreAnimatedAtomStateTraits<FBoundObjectPreAnimatedStateTraits>;

	struct FPreAnimatedAtomStorage : TPreAnimatedStateStorage_ObjectTraits<FPreAnimatedBoundObjectAtomStateTraits>
	{
		static TAutoRegisterPreAnimatedStorageID<FPreAnimatedAtomStorage> StorageID;
	};
	TAutoRegisterPreAnimatedStorageID<FPreAnimatedAtomStorage> FPreAnimatedAtomStorage::StorageID;

	/**
	 * Types of Atom evaluation we should run for a given sequence.
	 */
	enum class EAtomEvaluationType
	{
		Skip,
		Play,
		StopAndPlay,
		Stop
	};

	struct FGatherAtomInputs
	{
		using FInstanceObjectKey = UMovieSceneAtomSystem::FInstanceObjectKey;
		using FAtomInputsBySectionKey = UMovieSceneAtomSystem::FAtomInputsBySectionKey;
		using FAtomComponentInputEvaluationData = UMovieSceneAtomSystem::FAtomComponentInputEvaluationData;

		UMovieSceneAtomSystem* AtomSystem;

		FGatherAtomInputs(UMovieSceneAtomSystem* InAtomSystem)
			: AtomSystem(InAtomSystem)
		{
		}

		void ForEachAllocation(
			const FEntityAllocation* Allocation,
			TRead<FInstanceHandle> InstanceHandles,
			TRead<FMovieSceneAtomComponentData> AtomDatas,
			TRead<FMovieSceneAtomInputData> AtomInputDatas,
			TReadOneOrMoreOf<
			double, double, double,
			double, double, double,
			double, double, double,
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 7 
			FString, int64, bool>
#else
			FString, int32, bool >
#endif
			AtomInputResults) const
		{
			FAtomInputsBySectionKey& AtomInputsBySectionKey = AtomSystem->AtomInputsBySectionKey;

			const double* DoubleResults[9];
			{
				DoubleResults[0] = AtomInputResults.Get<0>();
				DoubleResults[1] = AtomInputResults.Get<1>();
				DoubleResults[2] = AtomInputResults.Get<2>();
				DoubleResults[3] = AtomInputResults.Get<3>();
				DoubleResults[4] = AtomInputResults.Get<4>();
				DoubleResults[5] = AtomInputResults.Get<5>();
				DoubleResults[6] = AtomInputResults.Get<6>();
				DoubleResults[7] = AtomInputResults.Get<7>();
				DoubleResults[8] = AtomInputResults.Get<8>();
			}
			const FString* StringResults = AtomInputResults.Get<9>();
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 7 
			const int64* IntegerResults = AtomInputResults.Get<10>();
#else
			const int32* IntegerResults = AtomInputResults.Get<10>();
#endif
			const bool* BoolResults = AtomInputResults.Get<11>();

			for (int32 Index = 0; Index < Allocation->Num(); ++Index)
			{
				const FMovieSceneAtomComponentData& AtomData = AtomDatas[Index];
				const FMovieSceneAtomInputData& AtomInputNames = AtomInputDatas[Index];

				FInstanceObjectKey SectionKey(InstanceHandles[Index], FObjectKey(AtomData.Section));
				FAtomComponentInputEvaluationData& AtomInputValues = AtomInputsBySectionKey.FindOrAdd(SectionKey);

				// Gather float inputs.
				for (int32 FloatIndex = 0; FloatIndex < 9; ++FloatIndex)
				{
					if (!AtomInputNames.FloatInputs[FloatIndex].IsNone() && ensure(DoubleResults[FloatIndex]))
					{
						AtomInputValues.Inputs_Float.Add(AtomInputNames.FloatInputs[FloatIndex], DoubleResults[FloatIndex][Index]);
					}
				}

				// Gather string inputs.
				if (!AtomInputNames.StringInput.IsNone() && ensure(StringResults))
				{
					AtomInputValues.Inputs_String.Add(AtomInputNames.StringInput, StringResults[Index]);
				}

				// Gather integer inputs.
				if (!AtomInputNames.IntInput.IsNone() && ensure(IntegerResults))
				{
					AtomInputValues.Inputs_Int.Add(AtomInputNames.IntInput, IntegerResults[Index]);
				}

				// Gather boolean inputs.
				if (!AtomInputNames.BoolInput.IsNone() && ensure(BoolResults))
				{
					AtomInputValues.Inputs_Bool.Add(AtomInputNames.BoolInput, BoolResults[Index]);
				}
			}
		}
	};

	struct FGatherAtomTriggers
	{
		using FInstanceObjectKey = UMovieSceneAtomSystem::FInstanceObjectKey;
		using FAtomInputsBySectionKey = UMovieSceneAtomSystem::FAtomInputsBySectionKey;
		using FAtomComponentInputEvaluationData = UMovieSceneAtomSystem::FAtomComponentInputEvaluationData;

		UMovieSceneAtomSystem* AtomSystem;

		FGatherAtomTriggers(UMovieSceneAtomSystem* InAtomSystem)
			: AtomSystem(InAtomSystem)
		{
		}

		void ForEachAllocation(
			const FEntityAllocation* Allocation,
			TRead<FInstanceHandle> InstanceHandles,
			TRead<FMovieSceneAtomComponentData> AtomDatas,
			TRead<FName> AtomTriggerNames) const
		{
			FAtomInputsBySectionKey& AtomInputsBySectionKey = AtomSystem->AtomInputsBySectionKey;

			for (int32 Index = 0; Index < Allocation->Num(); ++Index)
			{
				const FMovieSceneAtomComponentData& AtomData = AtomDatas[Index];
				const FName& AtomTriggerName = AtomTriggerNames[Index];

				FInstanceObjectKey SectionKey(InstanceHandles[Index], FObjectKey(AtomData.Section));
				FAtomComponentInputEvaluationData& AtomInputValues = AtomInputsBySectionKey.FindOrAdd(SectionKey);

				AtomInputValues.Inputs_Trigger.Add(AtomTriggerName);
			}
		}
	};

	struct FEvaluateAtom
	{
		static EAtomEvaluationType GetAtomEvaluationType(const FMovieSceneContext& Context)
		{
			if (Context.GetStatus() == EMovieScenePlayerStatus::Jumping &&
				!bPlayAtomWhenPlaybackJumps)
			{
				return EAtomEvaluationType::Skip;
			}

			if (Context.HasJumped())
			{
				// If the status says we jumped, we always stop all sounds, then allow them to be played again 
				// naturally if status == Playing (for example)
				return EAtomEvaluationType::StopAndPlay;
			}

			if (
				(Context.GetStatus() != EMovieScenePlayerStatus::Playing &&
				 Context.GetStatus() != EMovieScenePlayerStatus::Scrubbing &&
				 Context.GetStatus() != EMovieScenePlayerStatus::Stepping)
				||
				Context.GetDirection() == EPlayDirection::Backwards)
			{
				// stopped, recording, etc
				return EAtomEvaluationType::Stop;
			}

			return EAtomEvaluationType::Play;
		}

		UMovieSceneAtomSystem* AtomSystem;
		const FInstanceRegistry* InstanceRegistry;

		FEvaluateAtom(UMovieSceneAtomSystem* InAtomSystem)
			: AtomSystem(InAtomSystem)
		{
			InstanceRegistry = AtomSystem->GetLinker()->GetInstanceRegistry();
		}

		void ForEachAllocation(
			const FEntityAllocation* Allocation,
			TRead<FMovieSceneEntityID> EntityIDs,
			TRead<FRootInstanceHandle> RootInstanceHandles,
			TRead<FInstanceHandle> InstanceHandles,
			TRead<FMovieSceneAtomComponentData> AtomDatas,
			TRead<double> VolumeMultipliers,
			TRead<double> PitchMultipliers,
			TReadOptional<UObject*> BoundObjects) const
		{
			const FBuiltInComponentTypes* BuiltInComponents = FBuiltInComponentTypes::Get();

			const int32 Num = Allocation->Num();
			const bool bWantsRestoreState = Allocation->HasComponent(BuiltInComponents->Tags.RestoreState);

			for (int32 Index = 0; Index < Num; ++Index)
			{
				const FMovieSceneEntityID& EntityID = EntityIDs[Index];
				const FRootInstanceHandle& RootInstanceHandle = RootInstanceHandles[Index];
				const FInstanceHandle& InstanceHandle = InstanceHandles[Index];
				const FMovieSceneAtomComponentData& AtomData = AtomDatas[Index];

				const FSequenceInstance& Instance = InstanceRegistry->GetInstance(InstanceHandle);

				double VolumeMultiplier = VolumeMultipliers[Index];
				double PitchMultiplier = PitchMultipliers[Index];
				UObject* BoundObject = (BoundObjects.IsValid() ? BoundObjects[Index] : nullptr);

				Evaluate(EntityID, AtomData, Instance, RootInstanceHandle, VolumeMultiplier, PitchMultiplier, BoundObject, bWantsRestoreState);
			}
		}

	private:

		void Evaluate(
			const FMovieSceneEntityID& EntityID,
			const FMovieSceneAtomComponentData& AtomData,
			const FSequenceInstance& Instance,
			const FRootInstanceHandle& RootInstanceHandle,
			double VolumeMultiplier,
			double PitchMultiplier,
			UObject* BoundObject,
			bool bWantsRestoreState) const
		{
			const FMovieSceneContext& Context = Instance.GetContext();
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5
			UObject* PlaybackContext = Instance.GetSharedPlaybackState()->GetPlaybackContext();
#else
			IMovieScenePlayer* Player = Instance.GetPlayer();
			UObject* PlaybackContext = Player->GetPlaybackContext();
#endif

			UMovieSceneAtomSection* AtomSection = AtomData.Section;
			if (!ensureMsgf(AtomSection, TEXT("No valid Atom section found in Atom track component data!")))
			{
				return;
			}

			FInstanceHandle InstanceHandle(Instance.GetInstanceHandle());
			FObjectKey ActorKey(BoundObject);
			FObjectKey SectionKey(AtomSection);

			const EAtomEvaluationType EvalType = GetAtomEvaluationType(Context);
			if (EvalType == EAtomEvaluationType::StopAndPlay)
			{
				AtomSystem->StopSound(InstanceHandle, ActorKey, AtomData.Section);
			}
			else if (EvalType == EAtomEvaluationType::Stop)
			{
				AtomSystem->StopSound(InstanceHandle, ActorKey, AtomData.Section);
				return;
			}
			else if (EvalType == EAtomEvaluationType::Skip)
			{
				return;
			}

			// Root Atom track
			if (BoundObject == nullptr)
			{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
				const FMovieSceneActorReferenceChannel& AttachActorData = AtomSection->GetAttachActorData();
#else
				const FMovieSceneActorReferenceData& AttachActorData = AtomSection->GetAttachActorData();
#endif
				USceneComponent* AttachComponent = nullptr;
				FMovieSceneActorReferenceKey AttachKey;
				AttachActorData.Evaluate(Context.GetTime(), AttachKey);
				FMovieSceneObjectBindingID AttachBindingID = AttachKey.Object;
				if (AttachBindingID.IsValid())
				{
					// If the transform is set, otherwise use the bound actor's transform
					for (TWeakObjectPtr<> WeakObject : AttachBindingID.ResolveBoundObjects(Instance.GetSequenceID()
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5
						, Instance.GetSharedPlaybackState()
#else
						, *Player
#endif
					))
					{
						AActor* AttachActor = Cast<AActor>(WeakObject.Get());
						if (AttachActor)
						{
							AttachComponent = AtomSection->GetAttachComponent(AttachActor, AttachKey);
						}
						if (AttachComponent)
						{
							break;
						}
					}
				}

				FAtomComponentEvaluationData* EvaluationData = AtomSystem->GetAtomComponentEvaluationData(InstanceHandle, FObjectKey(), SectionKey);
				if (!EvaluationData)
				{
					// Initialize the sound
					UWorld* World = PlaybackContext ? PlaybackContext->GetWorld() : nullptr;
					EvaluationData = AtomSystem->AddRootAtomComponent(InstanceHandle, AtomSection, World);
					UAtomComponent* AtomComponent = EvaluationData ? EvaluationData->AtomComponent.Get() : nullptr;

					if (ensure(AtomComponent))
					{
						AtomSystem->PreAnimatedStorage->BeginTrackingEntity(EntityID, bWantsRestoreState, RootInstanceHandle, AtomComponent);
						AtomSystem->PreAnimatedStorage->CachePreAnimatedValue(
							FCachePreAnimatedValueParams(), AtomComponent,
							[](FObjectKey InKey) { return EPreAnimatedAtomStateType::AtomComponentLifespan; });

						//if (AtomSection->GetOnQueueSubtitles().IsBound())
						//{
						//	AtomComponent->OnQueueSubtitles = AtomSection->GetOnQueueSubtitles();
						//}
						if (AtomSection->GetOnAtomSoundFinished().IsBound())
						{
							AtomComponent->OnAtomSoundFinished = AtomSection->GetOnAtomSoundFinished();
						}
						if (AtomSection->GetOnAtomSoundPlaybackPercent().IsBound())
						{
							AtomComponent->OnAtomSoundPlaybackPercent = AtomSection->GetOnAtomSoundPlaybackPercent();
						}
					}
				}

				if (EvaluationData)
				{
					UAtomComponent* AtomComponent = EvaluationData->AtomComponent.Get();

					if (AtomComponent && (AtomComponent->GetAttachParent() != AttachComponent || AtomComponent->GetAttachSocketName() != AttachKey.SocketName))
					{
						AtomComponent->AttachToComponent(AttachComponent, FAttachmentTransformRules::KeepRelativeTransform, AttachKey.SocketName);
					}
					else if (!AttachComponent && (AtomComponent->GetAttachParent() != AttachComponent || AtomComponent->GetAttachSocketName() != AttachKey.SocketName))
					{
						AtomComponent->DetachFromComponent(FDetachmentTransformRules::KeepRelativeTransform);
					}

					EvaluationData->VolumeMultiplier = VolumeMultiplier * AtomSection->EvaluateEasing(Context.GetTime());
					EvaluationData->PitchMultiplier = PitchMultiplier;

					EnsureAudioIsPlaying(nullptr, InstanceHandle, *AtomSection, *EvaluationData, Context, PlaybackContext);
				}
			}

			// Object binding audio track
			else
			{
				FAtomComponentEvaluationData* EvaluationData = AtomSystem->GetAtomComponentEvaluationData(InstanceHandle, ActorKey, SectionKey);
				if (!EvaluationData)
				{
					// Initialize the sound
					EvaluationData = AtomSystem->AddBoundObjectAtomComponent(InstanceHandle, AtomSection, BoundObject);
					UAtomComponent* AtomComponent = EvaluationData ? EvaluationData->AtomComponent.Get() : nullptr;

					if (AtomComponent)
					{
						AtomSystem->PreAnimatedStorage->BeginTrackingEntity(EntityID, bWantsRestoreState, RootInstanceHandle, AtomComponent);
						AtomSystem->PreAnimatedStorage->CachePreAnimatedValue(
							FCachePreAnimatedValueParams(), AtomComponent,
							[](FObjectKey InKey) { return EPreAnimatedAtomStateType::AtomComponentLifespan; });

						//if (AtomSection->GetOnQueueSubtitles().IsBound())
						//{
						//	AtomComponent->OnQueueSubtitles = AtomSection->GetOnQueueSubtitles();
						//}
						if (AtomSection->GetOnAtomSoundFinished().IsBound())
						{
							AtomComponent->OnAtomSoundFinished = AtomSection->GetOnAtomSoundFinished();
						}
						if (AtomSection->GetOnAtomSoundPlaybackPercent().IsBound())
						{
							AtomComponent->OnAtomSoundPlaybackPercent = AtomSection->GetOnAtomSoundPlaybackPercent();
						}
					}
				}

				if (EvaluationData)
				{
					EvaluationData->VolumeMultiplier = VolumeMultiplier;
					EvaluationData->PitchMultiplier = PitchMultiplier;

					EnsureAudioIsPlaying(BoundObject, InstanceHandle, *AtomSection, *EvaluationData, Context, PlaybackContext);
				}
			}
		}

		void EnsureAudioIsPlaying(
			UObject* BoundObject,
			FInstanceHandle InstanceHandle,
			UMovieSceneAtomSection& AtomSection,
			FAtomComponentEvaluationData& EvaluationData,
			const FMovieSceneContext& Context,
			UObject* PlaybackContext) const
		{
			using FInstanceObjectKey = UMovieSceneAtomSystem::FInstanceObjectKey;
			using FAtomInputsBySectionKey = UMovieSceneAtomSystem::FAtomInputsBySectionKey;
			using FAtomComponentInputEvaluationData = UMovieSceneAtomSystem::FAtomComponentInputEvaluationData;

			ensureMsgf(EvaluationData.AtomComponent.IsValid(), TEXT("Trying to evaluate audio track on an invalid audio component"));
			UAtomComponent& AtomComponent = *EvaluationData.AtomComponent.Get();

			UWorld* World = PlaybackContext ? PlaybackContext->GetWorld() : nullptr;
			AWorldSettings* WorldSettings = World ? World->GetWorldSettings() : nullptr;

#if WITH_EDITOR
			//UScrubbedSound* ScrubbedSound = EvaluationData.ScrubbedSound.Get();
#endif // WITH_EDITOR

			AtomSystem->PreAnimatedStorage->CachePreAnimatedValue(
				FCachePreAnimatedValueParams(), &AtomComponent,
				[](FObjectKey InKey) { return EPreAnimatedAtomStateType::AudioPlaying; });

			if (AtomComponent.VolumeMultiplier != EvaluationData.VolumeMultiplier)
			{
				AtomComponent.SetVolumeMultiplier(EvaluationData.VolumeMultiplier);
			}

			if (AtomComponent.PitchMultiplier != EvaluationData.PitchMultiplier)
			{
				AtomComponent.SetPitchMultiplier(EvaluationData.PitchMultiplier);
			}

			//AtomComponent.bSuppressSubtitles = AtomSection.GetSuppressSubtitles();

			// Allow spatialization if we have any object we've been attached to.
			const bool bAllowSpatialization = (BoundObject != nullptr || AtomComponent.GetAttachParent() != nullptr);

			// Apply the input params.
			/*FAtomInputsBySectionKey& AtomInputsBySectionKey = AtomSystem->AtomInputsBySectionKey;
			FObjectKey SectionKey(&AtomSection);
			FAtomComponentInputEvaluationData* AtomInputs = AtomInputsBySectionKey.Find(SectionKey);
			if (AtomInputs)
			{
				SetAtomInputParameters(AtomInputs->Inputs_Float, AtomComponent);
				SetAtomInputParameters(AtomInputs->Inputs_String, AtomComponent);
				SetAtomInputParameters(AtomInputs->Inputs_Bool, AtomComponent);
				SetAtomInputParameters(AtomInputs->Inputs_Int, AtomComponent);
			}*/

			// Apply the AISAC params.
			TArray<FAisacControlAndCurve> AisacControlsAndCurves = AtomSection.GetAisacControlsAndCurves();
			for (auto& AisacControlAndCurve : AisacControlsAndCurves)
			{
				float AisacValue = 0.0f;
				AisacControlAndCurve.AisacValueCurve.Evaluate(Context.GetTime(), AisacValue);

				AtomComponent.SetAisacControlValue(AisacControlAndCurve.AisacControl, AisacValue);
			}

			FFrameNumber SectionStartFrame = (AtomSection.HasStartFrame() ? AtomSection.GetInclusiveStartFrame() : 0);
			
			// If this audio seciton is a scaling driver (ie, it has the section anchors decoration),
			//     we need to 'undo' the scaling from the evaluation time and use the scaled section start time
			FFrameTime EvalTime = Context.GetTime();
			UMovieSceneSectionAnchorsDecoration* AnchorsDecoration = AtomSection.FindDecoration<UMovieSceneSectionAnchorsDecoration>();
			if (AnchorsDecoration)
			{
				UMovieSceneScalingAnchors* ScalingAnchors = AtomSection.GetTypedOuter<UMovieScene>()->FindDecoration<UMovieSceneScalingAnchors>();
				if (const FMovieSceneScalingAnchor* AnchoredStart = ScalingAnchors->GetCurrentAnchors().Find(AnchorsDecoration->StartAnchor))
				{
					SectionStartFrame = AnchoredStart->Position;
					TOptional<FFrameTime> UnwarpedTime = ScalingAnchors->InverseRemapTimeCycled(EvalTime, EvalTime, FInverseTransformTimeParams());
					if (UnwarpedTime.IsSet())
					{
						EvalTime = UnwarpedTime.GetValue();
					}
				}
			}

			float SectionStartTimeSeconds = SectionStartFrame / Context.GetFrameRate();

			float InverseTimeDilation = 1.0f;
			const bool bUseTimeDilationToAdjustment = (bUseTimeDilationToAdjustAtomPlayDurationCVar && WorldSettings);

			if (bUseTimeDilationToAdjustment)
			{
				// Use time dilation to correct the duration so that the sound stops at the correct time.
				// Without this adjustment, time dialations < 1.0 will incorrectly attempt to play beyond the end of the section.
				const float EffectiveTimeDilation = WorldSettings->GetEffectiveTimeDilation();
				if (!FMath::IsNearlyEqual(EffectiveTimeDilation, 0.f))
				{
					InverseTimeDilation = (1.0f / EffectiveTimeDilation);
					SectionStartTimeSeconds *= InverseTimeDilation;
				}
			}

			const FFrameNumber AudioStartOffset = AtomSection.GetStartOffset();
			UAtomSoundBase* Sound = AtomSection.GetSound();

			float AudioTime = (EvalTime / Context.GetFrameRate()) * InverseTimeDilation
				- SectionStartTimeSeconds
				+ (float)Context.GetFrameRate().AsSeconds(AudioStartOffset);

			if (AudioTime >= 0.f && Sound)
			{
				if (bUseTimeDilationToAdjustment)
				{
					// Keep track of initial Audio and Context times when sound started playing.
					if (!(EvaluationData.LastAudioTime.IsSet() && EvaluationData.LastContextTime.IsSet()))
					{
						// Store current audio time and current context time
						EvaluationData.LastAudioTime = AudioTime;
						EvaluationData.LastContextTime = EvalTime / Context.GetFrameRate();
					}
					else
					{
						// Get previous AudioTime
						AudioTime = (EvaluationData.LastAudioTime.GetValue() < AudioTime) ? EvaluationData.LastAudioTime.GetValue() : AudioTime;
						float CurrContextTime = (EvalTime / Context.GetFrameRate());
						float PrevContextTime = EvaluationData.LastContextTime.GetValue();
						PrevContextTime = (PrevContextTime < CurrContextTime) ? PrevContextTime : CurrContextTime;

						// Get Time Delta between previous time in sequencer context and current time, not taking into account dilation.
						// Add to previous frame's audio time
						AudioTime += (CurrContextTime - PrevContextTime) * (InverseTimeDilation);

						EvaluationData.LastAudioTime = AudioTime;
						EvaluationData.LastContextTime = CurrContextTime;
					}
				}

				// Procedurally generated sounds don't have a defined duration so when the audio component is done, it's done
				if (Sound->IsProcedurallyGenerated())
				{
					if (Context.GetStatus() == EMovieScenePlayerStatus::Playing)
					{
						if (EvaluationData.bAtomComponentHasBeenPlayed && !AtomSection.GetLooping())
						{
							// If we're not a looping section and the AC is done, return
							// otherwise a looping section will restart the sound if it's not playing
							if (!AtomComponent.IsPlaying())
							{
								UE_LOG(LogMovieScene, Verbose, TEXT("Procedural sound Audio Component reached end of playback. Component: %s Sound: %s"), *AtomComponent.GetName(), *GetNameSafe(AtomComponent.Sound));
								return;
							}
						}
					}
					else
					{
						EvaluationData.bAtomComponentHasBeenPlayed = false;
					}
				}
				else
				{
					const float Duration = AtomMovieSceneHelpers::GetSoundDuration(Sound);
					if (!AtomSection.GetLooping() && AudioTime > Duration && Duration != 0.f)
					{
						// If this is Non-ProcedurallyGenerated audio, and it's not looping then check to see if it needs to be stopped
						if (AtomComponent.IsPlaying())
						{
							UE_LOG(LogMovieScene, Verbose, TEXT("Atom Component reached end of playback. Component: %s Sound: %s"), *AtomComponent.GetName(), *GetNameSafe(AtomComponent.Sound));
							AtomComponent.Stop();
						}

						return;
					}
					else
					{
						// Wrap AudioTime according to duration for Non-ProcedurallyGenerated audio that is looping
						AudioTime = Duration > 0.f ? FMath::Fmod(AudioTime, Duration) : AudioTime;
					}
				}
			}

			// If the Atom component is not playing we (may) need a state change. If the Atom component is playing
			// the wrong sound then we need a state change. If the audio playback time is significantly out of sync 
			// with the desired time then we need a state change.
			const bool bSoundsNeedPlaying = !AtomComponent.IsPlaying();
			const bool bSoundNeedsStateChange = AtomComponent.Sound != Sound;
			bool bSoundNeedsTimeSync = false;

			// Sync only if there is no time dilation because otherwise the system will constantly resync because audio 
			// playback is not dilated and will never match the expected playback time.
			const bool bDoTimeSync =
				World && WorldSettings &&
				(FMath::IsNearlyEqual(WorldSettings->GetEffectiveTimeDilation(), 1.f) ||
					!bIgnoreAtomSyncDuringWorldTimeDilationCVar);

			if (bDoTimeSync)
			{
				float CurrentGameTime = 0.0f;

				FAtomRuntime* AtomRuntime = World ? FAtomRuntimeManager::GetAtomRuntimeRawFromWorld(World) : nullptr;
				if (UseAtomClockForSequencerDesyncCVar && AtomRuntime)
				{
					CurrentGameTime = AtomRuntime->GetAtomClock();
				}
				else
				{
					CurrentGameTime = World ? World->GetAudioTimeSeconds() : 0.f;
				}

				// This tells us how much time has passed in the game world (and thus, reasonably, the audio playback)
				// so if we calculate that we should be playing say, 15s into the section during evaluation, but
				// we're only 5s since the last Play call, then we know we're out of sync. 
				if (EvaluationData.PartialDesyncComputation.IsSet())
				{
					const float PartialDesyncComputation = EvaluationData.PartialDesyncComputation.GetValue();
					float Desync = PartialDesyncComputation + AudioTime - CurrentGameTime;

					if (!FMath::IsNearlyZero(MaxSequenceAtomDesyncToleranceCVar) && FMath::Abs(Desync) > MaxSequenceAtomDesyncToleranceCVar)
					{
						UE_LOG(LogMovieScene, Verbose, TEXT("Atom Component detected a significant mismatch in (assumed) playback time versus the desired time. Desync: %6.2f(s) Desired Time: %6.2f(s). Component: %s sound: %s"), Desync, AudioTime, *AtomComponent.GetName(), *GetNameSafe(AtomComponent.Sound));
						bSoundNeedsTimeSync = true;
					}
				}
			}

			if (bSoundsNeedPlaying || bSoundNeedsStateChange || bSoundNeedsTimeSync)
			{
#if !NO_LOGGING
				FString ReasonMessage;
				if (bSoundsNeedPlaying)
				{
					ReasonMessage += TEXT("playing");
				}
				else if (bSoundNeedsStateChange)
				{
					ReasonMessage += TEXT("state change");
				}
				else
				{
					ReasonMessage += TEXT("time sync");
				}
				UE_LOG(LogMovieScene, Verbose, TEXT("Atom component needs %s. Component: %s"), *ReasonMessage, *AtomComponent.GetName());
#endif
				AtomComponent.bAllowSpatialization = bAllowSpatialization;
				AtomComponent.bOverrideAttenuation = AtomSection.GetOverrideAttenuation();
				AtomComponent.AttenuationSettings = AtomSection.GetAttenuationSettings();
				AtomComponent.AttenuationOverrides = AtomSection.GetAttenuationOverrides();

				// Apply extension settings for AtomComponent if available.
				if (AtomSection.IsApplyingExtensionSettings())
				{
					if (auto AtomComponentAsExtension = Cast<IAtomComponentExtension>(&AtomComponent))
					{
						AtomComponentAsExtension->ApplyExtensionSettings(AtomSection.GetAtomComponentExtensionSettings());
					}
				}

				// If our sound is currently the scrubbed sound, that means we're actively scrubbing
				// So we don't need to stop or set the sound again
				if (Context.GetStatus() != EMovieScenePlayerStatus::Scrubbing)
				{
					// Only call stop on the sound if it is actually playing. This prevents spamming
					// stop calls when a sound cue with a duration of zero is played.
					if (AtomComponent.IsPlaying() || bSoundNeedsTimeSync)
					{
						UE_LOG(LogMovieScene, Verbose, TEXT("Atom Component stopped due to needing a state change bIsPlaying: %d bNeedsTimeSync: %d. Component: %s sound: %s"), AtomComponent.IsPlaying(), bSoundNeedsTimeSync, *AtomComponent.GetName(), *GetNameSafe(AtomComponent.Sound));
						AtomComponent.Stop();

						UE_LOG(LogMovieScene, Verbose, TEXT("AtomComponent.Stop()"));
						if (Context.GetStatus() != EMovieScenePlayerStatus::Playing)
						{
							EvaluationData.bAtomComponentHasBeenPlayed = false;
						}
					}
				}

				// Only change the sound clip if it has actually changed. This calls Stop internally if needed.
				if (AtomComponent.Sound != Sound)
				{
					UE_LOG(LogMovieScene, Verbose, TEXT("Atom Component calling SetSound due to new sound. Component: %s OldSound: %s NewSound: %s"), *AtomComponent.GetName(), *GetNameSafe(AtomComponent.Sound), *GetNameSafe(Sound));
					AtomComponent.SetSound(Sound);
				}

#if WITH_EDITOR
				if (GIsEditor && World != nullptr && !World->IsPlayInEditor())
				{
					AtomComponent.bIsUISound = true;
					AtomComponent.bIsPreviewSound = true;
				}
				else
#endif // WITH_EDITOR
				{
					AtomComponent.bIsUISound = false;
				}

				if (AudioTime >= 0.f)
				{
					AtomComponent.CueSelectors = AtomSection.GetSelectorLabels();
					AtomComponent.CueFirstBlockIndex = AtomSection.GetBlockIndex();

					UE_LOG(LogMovieScene, Verbose, TEXT("Audio Component Play at Local Time: %6.2f CurrentTime: %6.2f(s) SectionStart: %6.2f(s), SoundDur: %6.2f OffsetIntoClip: %6.2f sound: %s"), AudioTime, (Context.GetTime() / Context.GetFrameRate()), SectionStartTimeSeconds, AtomComponent.Sound ? AtomComponent.Sound->GetDuration() : 0.0f, (float)Context.GetFrameRate().AsSeconds(AudioStartOffset), *GetNameSafe(AtomComponent.Sound));
					
/*#if WITH_EDITOR
					// We only want to perform granular scrubbing in the narrow case of a non-procedural sound wave
					// Otherwise, we fallback to simply restarting the sound at the given audio time.
					UAtomSoundWave* SoundWave = Cast<UAtomSoundWave>(Sound);
					bool bPerformGranularScrubbing = bEnableAtomGranularScrubbingCVar
						&& (nullptr != SoundWave)
						&& !SoundWave->IsProcedurallyGenerated()
						&& (nullptr != ScrubbedSound)
						&& Context.GetStatus() == EMovieScenePlayerStatus::Scrubbing;

					if (bPerformGranularScrubbing)
					{
						// If we're not playing the audio component, then set up the audio component to use the scrubbed sound wave and play it
						if (!AtomComponent.IsPlaying())
						{
							ScrubbedSound->SetSoundWave(SoundWave);
							ScrubbedSound->SetPlayheadTime(AudioTime);
							float MaxScrubWidthSeconds = 0.001f * (float)AtomScrubWidthMillisecondsCVar;
							ScrubbedSound->SetGrainDurationRange({ MaxScrubWidthSeconds, 0.05f });

							ScrubbedSound->SetIsScrubbing(true);
							ScrubbedSound->SetIsScrubbingWhileStationary(bEnableAtomGranularScrubbingWhileStationaryCVar);

							AtomComponent.SetSound(ScrubbedSound);
							AtomComponent.Play();
						}
						else
						{
							// If we're already playing, then just update the playhead time on the scrubbed sound
							// This will propagate the playhead time to the rendering ISoundGenerator
							ScrubbedSound->SetPlayheadTime(AudioTime);
						}
					}
					else
#endif // WITH_EDITOR */
					{
/* #if WITH_EDITOR
						if (ScrubbedSound)
						{
							ScrubbedSound->SetIsScrubbing(false);
						}
#endif // WITH_EDITOR */

						// Only change the sound clip if it has actually changed. This calls Stop internally if needed.
						if (AtomComponent.Sound != Sound)
						{
							UE_LOG(LogMovieScene, Verbose, TEXT("Atom Component calling SetSound due to new sound. Component: %s OldSound: %s NewSound: %s"), *AtomComponent.GetName(), *GetNameSafe(AtomComponent.Sound), *GetNameSafe(Sound));
							AtomComponent.SetSound(Sound);
						}

						AtomComponent.Play(AudioTime);

						if (Context.GetStatus() == EMovieScenePlayerStatus::Playing)
						{
							// Set that we've played an audio component. This is used by procedural sounds who have undefined duration.
							EvaluationData.bAtomComponentHasBeenPlayed = true;
						}

						// Keep track of when we asked this audio clip to play (in game time) so that we can figure 
						// out if there's a significant desync in the future.
						//
						// The goal is later to compare:
						//   (NewAudioTime - PreviousAudioTime) and 
						//   (NewGameTime - PreviousGameTime)
						//
						// If their difference is larger than some threshold, we have a desync. NewGameTime and 
						// NewAudioTime will be known next update, but PreviousGameTime and PreviousAudioTime
						// are known now. Let's store (-PreviousAudioTime + PreviousGameTime), and we will only 
						// need to add (NewAudioTime - NewGameTime).
						if (World)
						{
							FAtomRuntime* AtomRuntime = FAtomRuntimeManager::GetAtomRuntimeRawFromWorld(World);
							if (UseAtomClockForSequencerDesyncCVar && AtomRuntime)
							{
								EvaluationData.PartialDesyncComputation = AtomRuntime->GetAtomClock() - AudioTime;
							}
							else
							{
								EvaluationData.PartialDesyncComputation = World->GetAudioTimeSeconds() - AudioTime;
							}
						}
					}
				}
			}

			if (Context.GetStatus() == EMovieScenePlayerStatus::Stepping || Context.GetStatus() == EMovieScenePlayerStatus::Jumping)
			{
				float ScrubDuration = AtomTrackConstants::ScrubDuration;
				if (FAtomRuntime* AtomRuntime = AtomComponent.GetAtomRuntime())
				{
					constexpr float MinScrubFrameRateFactor = 1.5f;
					float RuntimeDeltaTime = AtomRuntime->GetGameDeltaTime();

					// When operating at very low frame-rates (<20fps), a single frame will be
					// longer than the hard coded scrub duration of 50ms in which case the delayed
					// stop will trigger on the same frame that the sound starts playing and
					// no audio will be heard. Here we increase the scrub duration to be greater than
					// a single frame if necessary.
					ScrubDuration = FMath::Max(ScrubDuration, RuntimeDeltaTime * MinScrubFrameRateFactor);
				}

				// While scrubbing, play the sound for a short time and then cut it.
				AtomComponent.StopDelayed(ScrubDuration);
			}

			/*if (AtomComponent.IsPlaying() && AtomInputs)
			{
				SetAtomInputTriggers(AtomInputs->Inputs_Trigger, AtomComponent);
			}*/

			if (bAllowSpatialization)
			{
				if (FAtomRuntime* AtomRuntime = AtomComponent.GetAtomRuntime())
				{
					DECLARE_CYCLE_STAT(TEXT("FAtomThreadTask.MovieSceneUpdateAtomTransform"), STAT_MovieSceneUpdateAtomTransform, STATGROUP_TaskGraphTasks);
					AtomRuntime->SendCommandToActiveSounds(AtomComponent.GetAtomComponentID(), [ActorTransform = AtomComponent.GetComponentTransform()](FAtomActiveSound& ActiveSound)
						{
							ActiveSound.bLocationDefined = true;
							ActiveSound.Transform = ActorTransform;
						}, GET_STATID(STAT_MovieSceneUpdateAtomTransform));
				}
			}
		}

		// Helper method for firing all triggered audio triggers.
		/*void SetAtomInputTriggers(const TArray<FName>& Inputs, IAtomParameterControllerInterface& InParamaterInterface) const
		{
			for (const FName& TriggerName : Inputs)
			{
				InParamaterInterface.SetTriggerParameter(TriggerName);
			};
		}*/

		// Helper template to set all audio input values previously evaluated.
		/*template<typename ValueType>
		void SetAtomInputParameters(TMap<FName, ValueType>& Inputs, IAtomParameterControllerInterface& InParamaterInterface) const
		{
			for (TPair<FName, ValueType>& Pair : Inputs)
			{
				InParamaterInterface.SetParameter<ValueType>(Pair.Key, MoveTempIfPossible(Pair.Value));
			};
		}*/
	};

} // namespace UE::MovieScene

UMovieSceneAtomSystem::UMovieSceneAtomSystem(const FObjectInitializer& ObjInit)
	: UMovieSceneEntitySystem(ObjInit)
{
	using namespace UE::MovieScene;

	RelevantComponent = FMovieSceneAtomComponentTypes::Get()->Atom;
	Phase = ESystemPhase::Scheduling;

	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		const FBuiltInComponentTypes* BuiltInComponents = FBuiltInComponentTypes::Get();
		const FMovieSceneAtomComponentTypes* TrackComponents = FMovieSceneAtomComponentTypes::Get();

		// We consume the result of all possible audio input channels.
		for (int32 Index = 0; Index < 9; ++Index)
		{
			DefineComponentConsumer(GetClass(), BuiltInComponents->DoubleResult[Index]);
		}
		DefineComponentConsumer(GetClass(), BuiltInComponents->StringResult);
		DefineComponentConsumer(GetClass(), BuiltInComponents->IntegerResult);
		DefineComponentConsumer(GetClass(), BuiltInComponents->BoolResult);
		DefineComponentConsumer(GetClass(), TrackComponents->AtomTriggerName);
	}
}

void UMovieSceneAtomSystem::OnLink()
{
	using namespace UE::MovieScene;

	PreAnimatedStorage = Linker->PreAnimatedState.GetOrCreateStorage<FPreAnimatedAtomStorage>();
}

void UMovieSceneAtomSystem::OnUnlink()
{
	using namespace UE::MovieScene;

	for (const TPair<FObjectKey, FAtomComponentBySectionKey>& AtomComponentsForActor : AtomComponentsByActorKey)
	{
		for (const TPair<FInstanceObjectKey, FAtomComponentEvaluationData>& AtomComponentForSection : AtomComponentsForActor.Value)
		{
			UAtomComponent* AtomComponent = AtomComponentForSection.Value.AtomComponent.Get();
			if (AtomComponent)
			{
				UObject* Actor = AtomComponentsForActor.Key.ResolveObjectPtr();
				UObject* Section = AtomComponentForSection.Key.Value.ResolveObjectPtr();
				UE_LOG(LogMovieScene, Warning, TEXT("Cleaning Atom component '%s' for section '%s' on actor '%s'"),
					*AtomComponent->GetPathName(),
					Section ? *Section->GetPathName() : TEXT("<null>"),
					Actor ? *Actor->GetPathName() : TEXT("<null>"));
			}
		}
	}

	AtomComponentsByActorKey.Reset();
	AtomInputsBySectionKey.Reset();
}

void UMovieSceneAtomSystem::ResetSharedData()
{
	AtomInputsBySectionKey.Reset();
	for (TPair<FObjectKey, FAtomComponentBySectionKey>& AtomComponentsForActor : AtomComponentsByActorKey)
	{
		for (TPair<FInstanceObjectKey, FAtomComponentEvaluationData>& AtomComponentForSection : AtomComponentsForActor.Value)
		{
			AtomComponentForSection.Value.bEvaluatedThisFrame = false;
		}
	}
}

void UMovieSceneAtomSystem::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	Super::AddReferencedObjects(InThis, Collector);
/*#if WITH_EDITOR
	UMovieSceneAtomSystem* This = CastChecked<UMovieSceneAtomSystem>(InThis);
	for (auto& ActorPair : This->AtomComponentsByActorKey)
	{
		for (auto& SectionPair : ActorPair.Value)
		{
			FAtomComponentEvaluationData& EvalData = SectionPair.Value;
			if (EvalData.ScrubbedSound)
			{
				Collector.AddReferencedObject(EvalData.ScrubbedSound);
			}
		}
	}
#endif*/
}

void UMovieSceneAtomSystem::OnSchedulePersistentTasks(UE::MovieScene::IEntitySystemScheduler* TaskScheduler)
{
	if (!GEngine || !GEngine->UseSound())
	{
		return;
	}

	using namespace UE::MovieScene;

	const FBuiltInComponentTypes* BuiltInComponents = FBuiltInComponentTypes::Get();
	const FMovieSceneAtomComponentTypes* TrackComponents = FMovieSceneAtomComponentTypes::Get();

	// Reset shared data.
	FTaskID ResetSharedDataTask = TaskScheduler->AddMemberFunctionTask(FTaskParams(TEXT("Reset Atom Data")), this, &UMovieSceneAtomSystem::ResetSharedData);

	// Gather audio input values computed by the channel evaluators.
	FTaskID GatherInputsTask = FEntityTaskBuilder()
		.Read(BuiltInComponents->InstanceHandle)
		.Read(TrackComponents->Atom)
		.Read(TrackComponents->AtomInputs)
		.ReadOneOrMoreOf(
			BuiltInComponents->DoubleResult[0], BuiltInComponents->DoubleResult[1], BuiltInComponents->DoubleResult[2],
			BuiltInComponents->DoubleResult[3], BuiltInComponents->DoubleResult[4], BuiltInComponents->DoubleResult[5],
			BuiltInComponents->DoubleResult[6], BuiltInComponents->DoubleResult[7], BuiltInComponents->DoubleResult[8],
			BuiltInComponents->StringResult,
			BuiltInComponents->IntegerResult,
			BuiltInComponents->BoolResult)
		.Schedule_PerAllocation<FGatherAtomInputs>(&Linker->EntityManager, TaskScheduler, this);

	TaskScheduler->AddPrerequisite(ResetSharedDataTask, GatherInputsTask);

	// Gather up audio triggers
	FTaskID GatherTriggersTask = FEntityTaskBuilder()
		.Read(BuiltInComponents->InstanceHandle)
		.Read(TrackComponents->Atom)
		.Read(TrackComponents->AtomTriggerName)
		.Schedule_PerAllocation<FGatherAtomTriggers>(&Linker->EntityManager, TaskScheduler, this);

	TaskScheduler->AddPrerequisite(ResetSharedDataTask, GatherTriggersTask);

	// Next, evaluate audio to play and use the gathered Atom input values to set on the Atom components.
	FTaskID EvaluateAudioTask = FEntityTaskBuilder()
		.ReadEntityIDs()
		.Read(BuiltInComponents->RootInstanceHandle)
		.Read(BuiltInComponents->InstanceHandle)
		.Read(TrackComponents->Atom)
		.Read(BuiltInComponents->DoubleResult[0]) // Volume
		.Read(BuiltInComponents->DoubleResult[1]) // Pitch multiplier
		.ReadOptional(BuiltInComponents->BoundObject)
		.SetDesiredThread(Linker->EntityManager.GetGatherThread())
		.Schedule_PerAllocation<FEvaluateAtom>(&Linker->EntityManager, TaskScheduler, this);

	TaskScheduler->AddPrerequisite(GatherInputsTask, EvaluateAudioTask);
	TaskScheduler->AddPrerequisite(GatherTriggersTask, EvaluateAudioTask);
	TaskScheduler->AddPrerequisite(ResetSharedDataTask, EvaluateAudioTask);
}

void UMovieSceneAtomSystem::OnRun(FSystemTaskPrerequisites& InPrerequisites, FSystemSubsequentTasks& Subsequents)
{
	MOVIESCENE_DETAILED_SCOPE_CYCLE_COUNTER(MovieSceneEval_AudioTrack_Evaluate)

	if (!GEngine || !GEngine->UseSound())
	{
		return;
	}

	using namespace UE::MovieScene;

	const FBuiltInComponentTypes* BuiltInComponents = FBuiltInComponentTypes::Get();
	const FMovieSceneAtomComponentTypes* TrackComponents = FMovieSceneAtomComponentTypes::Get();

	// Reset shared data.
	ResetSharedData();

	// Gather audio input values computed by the channel evaluators.
	FSystemTaskPrerequisites Prereqs;

	FGraphEventRef Task = FEntityTaskBuilder()
		.Read(BuiltInComponents->InstanceHandle)
		.Read(TrackComponents->Atom)
		.Read(TrackComponents->AtomInputs)
		.ReadOneOrMoreOf(
			BuiltInComponents->DoubleResult[0], BuiltInComponents->DoubleResult[1], BuiltInComponents->DoubleResult[2],
			BuiltInComponents->DoubleResult[3], BuiltInComponents->DoubleResult[4], BuiltInComponents->DoubleResult[5],
			BuiltInComponents->DoubleResult[6], BuiltInComponents->DoubleResult[7], BuiltInComponents->DoubleResult[8],
			BuiltInComponents->StringResult,
			BuiltInComponents->IntegerResult,
			BuiltInComponents->BoolResult)
		.template Dispatch_PerAllocation<FGatherAtomInputs>(&Linker->EntityManager, InPrerequisites, nullptr, this);
	if (Task)
	{
		Prereqs.AddRootTask(Task);
	}

	/*Task = FEntityTaskBuilder()
		.Read(TrackComponents->Audio)
		.Read(TrackComponents->AtomTriggerName)
		.template Dispatch_PerAllocation<FGatherAtomTriggers>(&Linker->EntityManager, InPrerequisites, nullptr, this);
	if (Task)
	{
		Prereqs.AddRootTask(Task);
	}*/

	// Next, evaluate audio to play and use the gathered audio input values to set on the Atom components.
	FEntityTaskBuilder()
		.ReadEntityIDs()
		.Read(BuiltInComponents->RootInstanceHandle)
		.Read(BuiltInComponents->InstanceHandle)
		.Read(TrackComponents->Atom)
		.Read(BuiltInComponents->DoubleResult[0]) // Volume
		.Read(BuiltInComponents->DoubleResult[1]) // Pitch multiplier
		.ReadOptional(BuiltInComponents->BoundObject)
		.SetDesiredThread(Linker->EntityManager.GetGatherThread())
		.template Dispatch_PerAllocation<FEvaluateAtom>(&Linker->EntityManager, Prereqs, &Subsequents, this);
}

UMovieSceneAtomSystem::FAtomComponentEvaluationData* UMovieSceneAtomSystem::GetAtomComponentEvaluationData(FInstanceHandle InstanceHandle, FObjectKey ActorKey, FObjectKey SectionKey)
{
	FAtomComponentBySectionKey* Map = AtomComponentsByActorKey.Find(ActorKey);
	if (Map != nullptr)
	{
		// First, check for an exact match for this entity
		FInstanceObjectKey DataKey{ InstanceHandle, SectionKey };
		FAtomComponentEvaluationData* ExistingData = Map->Find(DataKey);
		if (ExistingData != nullptr)
		{
			if (ExistingData->AtomComponent.IsValid())
			{
				return ExistingData;
			}
		}

		// If no exact match, check for any AtomComponent that isn't busy
		for (FAtomComponentBySectionKey::ElementType& Pair : *Map)
		{
			UAtomComponent* ExistingComponent = Pair.Value.AtomComponent.Get();
			if (ExistingComponent && !ExistingComponent->IsPlaying())
			{
				// Replace this entry with the new entity ID to claim it
				FAtomComponentEvaluationData MovedData(Pair.Value);
				Map->Remove(Pair.Key);
				MovedData.PartialDesyncComputation.Reset();
				MovedData.LastAudioTime.Reset();
				MovedData.LastContextTime.Reset();
				return &Map->Add(DataKey, MovedData);
			}
		}
	}

	return nullptr;
}

UMovieSceneAtomSystem::FAtomComponentEvaluationData* UMovieSceneAtomSystem::AddBoundObjectAtomComponent(FInstanceHandle InstanceHandle, UMovieSceneAtomSection* Section, UObject* PrincipalObject)
{
	using namespace UE::MovieScene;

	FObjectKey ObjectKey(PrincipalObject);
	FObjectKey SectionKey(Section);

	FAtomComponentBySectionKey& ActorAtomComponentMap = AtomComponentsByActorKey.FindOrAdd(ObjectKey);

	FAtomComponentEvaluationData* ExistingData = GetAtomComponentEvaluationData(InstanceHandle, ObjectKey, SectionKey);
	if (!ExistingData)
	{
		UAtomSoundSimple* TempPlaybackAtomCue = NewObject<UAtomSoundSimple>();

		AActor* Actor = nullptr;
		USceneComponent* SceneComponent = nullptr;
		FString ObjectName;

		if (PrincipalObject->IsA<AActor>())
		{
			Actor = Cast<AActor>(PrincipalObject);
			SceneComponent = Actor->GetRootComponent();
			ObjectName =
#if WITH_EDITOR
				Actor->GetActorLabel();
#else
				Actor->GetName();
#endif
		}
		else if (PrincipalObject->IsA<UActorComponent>())
		{
			UActorComponent* ActorComponent = Cast<UActorComponent>(PrincipalObject);
			Actor = ActorComponent->GetOwner();
			SceneComponent = Cast<USceneComponent>(ActorComponent);
			ObjectName = ActorComponent->GetName();
		}

		if (!Actor || !SceneComponent)
		{
			const int32 RowIndex = Section->GetRowIndex();
			UE_LOG(LogMovieScene, Warning, TEXT("Failed to find scene component for spatialized Atom track (row %d)."), RowIndex);
			return nullptr;
		}

		FAtomRuntime::FCreateComponentParams Params(Actor->GetWorld(), Actor);
		Params.AtomComponentClass = Section->GetAtomComponentClass();
		UAtomComponent* NewComponent = FAtomRuntime::CreateComponent(TempPlaybackAtomCue, Params);
		
		if (!NewComponent)
		{
			const int32 RowIndex = Section->GetRowIndex();
			UE_LOG(LogMovieScene, Warning, TEXT("Failed to create Atom component for spatialized Atom track (row %d on %s)."), RowIndex, *ObjectName);
			return nullptr;
		}

		NewComponent->SetFlags(RF_Transient);
		NewComponent->AttachToComponent(SceneComponent, FAttachmentTransformRules::KeepRelativeTransform);

		FInstanceObjectKey DataKey{ InstanceHandle, SectionKey };
		ExistingData = &ActorAtomComponentMap.Add(DataKey);
		ExistingData->AtomComponent = NewComponent;
		ExistingData->bAtomComponentHasBeenPlayed = false;

/*#if WITH_EDITOR
		static int32 ScrubSoundCounter = 0;
		UScrubbedSound* ScrubbedSound = NewObject<UScrubbedSound>(Actor, FName(*FString::Printf(TEXT("ScrubbedSound_Bound_%i"), ScrubSoundCounter++)));
		if (!ScrubbedSound)
		{
			const int32 RowIndex = Section->GetRowIndex();
			UE_LOG(LogMovieScene, Warning, TEXT("Failed to create scrubbed sound audio track (row %d on %s)."), RowIndex, *ObjectName);
		}
		else
		{
			ScrubbedSound->SetFlags(RF_Transient);
			ExistingData->ScrubbedSound = TObjectPtr<UScrubbedSound>(ScrubbedSound);
		}
#endif // WITH_EDITOR*/
	}

	return ExistingData;
}

UMovieSceneAtomSystem::FAtomComponentEvaluationData* UMovieSceneAtomSystem::AddRootAtomComponent(FInstanceHandle InstanceHandle, UMovieSceneAtomSection* Section, UWorld* World)
{
	using namespace UE::MovieScene;

	FObjectKey NullKey;
	FObjectKey SectionKey(Section);

	FAtomComponentBySectionKey& RootAtomComponentMap = AtomComponentsByActorKey.FindOrAdd(NullKey);

	FAtomComponentEvaluationData* ExistingData = GetAtomComponentEvaluationData(InstanceHandle, NullKey, SectionKey);
	if (!ExistingData)
	{
		UAtomSoundSimple* TempPlaybackAtomCue = NewObject<UAtomSoundSimple>();

		FAtomRuntime::FCreateComponentParams Params(World);
		Params.AtomComponentClass = Section->GetAtomComponentClass();
		UAtomComponent* NewComponent = FAtomRuntime::CreateComponent(TempPlaybackAtomCue, Params);

		if (!NewComponent)
		{
			const int32 RowIndex = Section->GetRowIndex();
			UE_LOG(LogMovieScene, Warning, TEXT("Failed to create Atom component for root Atom track (row %d)."), RowIndex);
			return nullptr;
		}

		NewComponent->SetFlags(RF_Transient);

		FInstanceObjectKey DataKey{ InstanceHandle, SectionKey };
		ExistingData = &RootAtomComponentMap.Add(DataKey);
		ExistingData->AtomComponent = NewComponent;
		ExistingData->bAtomComponentHasBeenPlayed = false;

/*#if WITH_EDITOR
		static int32 ScrubSoundCounter = 0;
		UScrubbedSound* ScrubbedSound = NewObject<UScrubbedSound>(World->GetCurrentLevel(), FName(*FString::Printf(TEXT("ScrubbedSound_Root_%i"), ScrubSoundCounter++)));
		if (!ScrubbedSound)
		{
			const int32 RowIndex = Section->GetRowIndex();
			UE_LOG(LogMovieScene, Warning, TEXT("Failed to create scrubbed sound for root audio track (row %d)."), RowIndex);
		}
		else
		{
			ScrubbedSound->SetFlags(RF_Transient);
			ExistingData->ScrubbedSound = TObjectPtr<UScrubbedSound>(ScrubbedSound);
		}
#endif // WITH_EDITOR*/
	}

	return ExistingData;
}

void UMovieSceneAtomSystem::StopSound(FInstanceHandle InstanceHandle, FObjectKey ActorKey, FObjectKey SectionKey)
{
	if (FAtomComponentBySectionKey* Map = AtomComponentsByActorKey.Find(ActorKey))
	{
		FInstanceObjectKey DataKey{ InstanceHandle, SectionKey };
		if (FAtomComponentEvaluationData* Data = Map->Find(DataKey))
		{
			if (UAtomComponent* AtomComponent = Data->AtomComponent.Get())
			{
				AtomComponent->Stop();
			}

			Data->bAtomComponentHasBeenPlayed = false;
		}
	}
}
