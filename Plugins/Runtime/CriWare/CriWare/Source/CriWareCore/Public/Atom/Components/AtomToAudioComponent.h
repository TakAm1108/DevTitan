#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "UObject/ObjectMacros.h"
#include "Components/SynthComponent.h"
#include "AudioResampler.h"
#include "AudioDevice.h"
#include "Runtime/Launch/Resources/Version.h"

#include "Atom/AtomUtility.h"

#include "AtomToAudioComponent.generated.h"

#define CRI_API CRIWARECORE_API

namespace Atom::Asr
{
	struct FBufferParams
	{
		FBufferParams() {}

		const int32 ReceivingBufferSizeInFrames = 1024;
		const float AsrToAudioBufferRatio = 3.0f;
		const float InitialSilenceFillRatio = 1.0f;
	};

	class FAsrBuffer
	{
	public:

		FAsrBuffer(int32 InitialNumChannels = 2, FBufferParams&& Params = FBufferParams());

		int32 EnqueueData(TArray<TArray<float>>& AtomData, int32 NumChannels, int NumFrames, float SampleRateRatio = 1.0f);
		int32 PushData(TArray<float> InData);
		int32 PopData(int32 NumResquestedSamples, float* OutBuffer);
		int32 GetRemainder() const { return Buffer.Remainder(); }
		void Reset(int NumChannels, float SampleRateRatio = 1.0f);
		bool IsEmpty() const;

	private:

		bool IsFull() const;

		FBufferParams BufferParams;
		Atom::FCircularSampleBuffer Buffer;
		Audio::FResampler AudioResampler;
		int32 NumChannels;
		float SampleRateRatio;

		TArray<float> TempInterleavedBuffer;
		TArray<float> SampleRateConversionBuffer;
	};
}

// Forward Declarations
class UAtomRack;
class FAtomRuntime;

namespace Atom
{
	/**
	 * An `ISoundGenerator` implementation to pump some audio from Asr into this synth component
	 */
	class FRackToAudioSoundGenerator : public ISoundGenerator
	{
	public:

		FRackToAudioSoundGenerator();
		virtual ~FRackToAudioSoundGenerator() = default;

		void Initialize(const FSoundGeneratorInitParams& InitParams, int32 InRackID, int32 InNumChannels, int32 InSampleRate);
		bool IsInitialized() const { return bInitialized.load(); }
		void EmptyBuffers() { Buffers.Empty(); OutputBuffers.Empty(); }
		
		//~ Begin FSoundGenerator 
		virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override { return 1024; }
		virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;
		virtual bool IsFinished() const override;
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
		virtual int32 GetNumChannels() const override { return NumChannels; }
#endif
		//~ End FSoundGenerator

	private:
		FSoundGeneratorInitParams Params;

		Atom::Asr::FAsrBuffer AsrBuffer;
		TArray<TArray<float>> Buffers;
		TArray<float*> OutputBuffers;

		int32 RackID;
		int32 RackSampleRate;
		int32 RackNumChannels;
		int32 SampleRate;
		int32 NumChannels;

	public:
		std::atomic<bool> bInitialized = false;
	};
}

UCLASS(ClassGroup = (Atom), meta = (BlueprintSpawnableComponent))
class UAtomToAudioComponent : public USynthComponent
{
	GENERATED_BODY()

public:

	CRI_API UAtomToAudioComponent(const FObjectInitializer& ObjectInitializer);

	CRI_API virtual void BeginPlay() override;
	CRI_API virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:

	CRI_API FAtomRuntime* GetAtomRuntime() const;
	CRI_API virtual bool Init(int32& SampleRate) override;
	CRI_API virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& InParams) override;

private:

	UPROPERTY(Transient)
	TObjectPtr<UAtomRack> Rack;

	TSharedPtr<Atom::FRackToAudioSoundGenerator, ESPMode::ThreadSafe> SoundGenerator;

	static int32 InstanceCount;
};

#undef CRI_API