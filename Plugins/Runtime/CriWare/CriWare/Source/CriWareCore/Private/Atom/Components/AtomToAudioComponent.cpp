
#include "Atom/Components/AtomToAudioComponent.h"

#include "CriWareApi.h"
#include "CriWare.h"
#include "Atom/AtomRack.h"
#include "Atom/AtomRuntime.h"
#include "Atom/AtomRuntimeManager.h"
#if WITH_EDITOR
#include "Atom/AtomRuntimeUnrealAudio.h"
#endif

namespace Atom::Asr
{
	FAsrBuffer::FAsrBuffer(int InitialNumChannels, FBufferParams && InParams)
		: BufferParams(MoveTemp(InParams))
		, Buffer(BufferParams.ReceivingBufferSizeInFrames * InitialNumChannels * BufferParams.AsrToAudioBufferRatio)
		, NumChannels(InitialNumChannels)
		, SampleRateRatio(1.0f)
	{
		Buffer.PushZeros(NumChannels * BufferParams.ReceivingBufferSizeInFrames * BufferParams.InitialSilenceFillRatio);
		AudioResampler.Init(Audio::EResamplingMethod::Linear, 1.0f, NumChannels);
	}

	int32 FAsrBuffer::EnqueueData(TArray<TArray<float>>&InData, int32 InNumChannels, int NumFrames, float InSampleRateRatio)
	{
		if (InNumChannels != NumChannels || SampleRateRatio != InSampleRateRatio)
		{
			// scratch all and reset
			Reset(InNumChannels, InSampleRateRatio);
		}

		const int32 NumSamples = NumFrames * NumChannels;

		TempInterleavedBuffer.Reset();
		TempInterleavedBuffer.AddZeroed(NumSamples);

		// interleave data and discared useless data
		for (int32 FrameIndex = 0; FrameIndex < NumFrames; ++FrameIndex)
		{
			for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
			{
				TempInterleavedBuffer[FrameIndex * NumChannels + ChannelIndex] = InData[ChannelIndex][FrameIndex];
			}
		}

		if (!FMath::IsNearlyEqual(SampleRateRatio, 1.0f))
		{
			UE_LOG(LogCriWareAtom, VeryVerbose, TEXT("AsrBuffer: Sample rate conversion ratio is : %f."), SampleRateRatio);
			AudioResampler.SetSampleRateRatio(SampleRateRatio);

			int32 NumConvertedFrames = NumSamples * SampleRateRatio;
			int32 OutNumFrames = INDEX_NONE;

			SampleRateConversionBuffer.Reset();
			SampleRateConversionBuffer.AddZeroed(NumConvertedFrames * NumChannels);

			int32 ErrorCode = AudioResampler.ProcessAudio(TempInterleavedBuffer.GetData(), NumFrames, false, SampleRateConversionBuffer.GetData(), NumConvertedFrames, OutNumFrames);
			ensure(OutNumFrames <= NumConvertedFrames);
			if (ErrorCode != 0)
			{
				UE_LOG(LogCriWareAtom, Warning, TEXT("AsrBuffer: Problem occured resampling Atom rack PCM data."));
				ensure(false);
			}
			// due to resampler implementation details, it's possible to have the number of output samples not match up to the number of requested samples. We shrink the SRC buffer in that case
			UE_LOG(LogCriWareAtom, VeryVerbose, TEXT("AsrBuffer: Calculated SRC buffer size: %i. Actual output frames: %i."), NumConvertedFrames, OutNumFrames);
			SampleRateConversionBuffer.SetNum(OutNumFrames * NumChannels);

			return PushData(SampleRateConversionBuffer);
		}

		return PushData(TempInterleavedBuffer);
	}

	int32 FAsrBuffer::PushData(TArray<float> InData)
	{
		return Buffer.Push(InData.GetData(), InData.Num());
	}

	int32 FAsrBuffer::PopData(int32 NumRequestedSamples, float* OutBuffer)
	{
		return Buffer.Pop(OutBuffer, NumRequestedSamples);
	}

	void FAsrBuffer::Reset(int InNumChannels, float InSampleRateRatio)
	{
		if (InNumChannels != NumChannels)
		{
			AudioResampler.Init(Audio::EResamplingMethod::Linear, 1.0f, InNumChannels);
		}

		NumChannels = InNumChannels;
		SampleRateRatio = InSampleRateRatio;
		Buffer.SetCapacity(NumChannels * BufferParams.ReceivingBufferSizeInFrames * BufferParams.AsrToAudioBufferRatio * SampleRateRatio);
		Buffer.PushZeros(NumChannels * BufferParams.ReceivingBufferSizeInFrames * BufferParams.InitialSilenceFillRatio * SampleRateRatio);
	}

	bool FAsrBuffer::IsEmpty() const
	{
		return Buffer.Remainder() == Buffer.GetCapacity();
	}

	bool FAsrBuffer::IsFull() const
	{
		return Buffer.Remainder() == 0;
	}
} // namespace

namespace Atom
{
	FRackToAudioSoundGenerator::FRackToAudioSoundGenerator()
		: RackID(INDEX_NONE)
		, RackSampleRate(0)
		, RackNumChannels(0)
		, SampleRate(0)
		, NumChannels(0)
	{}

	void FRackToAudioSoundGenerator::Initialize(const FSoundGeneratorInitParams& InitParams, int32 InRackID, int32 InNumChannels, int32 InSampleRate)
	{
		bInitialized = false;

		if (InRackID != INDEX_NONE)
		{
			RackID = InRackID;
			RackNumChannels = InNumChannels;
			RackSampleRate = InSampleRate;
			SampleRate = InitParams.SampleRate;
			NumChannels = InitParams.NumChannels;

			Buffers.AddDefaulted(RackNumChannels);
			OutputBuffers.AddDefaulted(RackSampleRate);

			bInitialized = true;
		}
	}

	int32 FRackToAudioSoundGenerator::OnGenerateAudio(float* OutAudio, int32 NumSamples)
	{
		if (!IsInitialized())
		{
			FMemory::Memset(OutAudio, 0, NumSamples * sizeof(float));
			return NumSamples;
		}

		const int32 NumFrames = NumSamples / RackNumChannels;
		const int32 NumChannelsToUse = FMath::Min(RackNumChannels, NumChannels);
		const int32 NumBufferedFrames = FCriWareApi::criAtomExAsrRack_GetNumBufferedSamples((CriAtomExAsrRackId)RackID); // Atom use 'samples' as 'frames'
		const int32 NumFramesToUse = NumFrames;
		const int32 NumFramesToRequest = FMath::Min(NumBufferedFrames, FMath::Max(AsrBuffer.GetRemainder() / RackNumChannels, 0));

		// not interleaved
		for (int32 ChannelIndex = 0; ChannelIndex < RackNumChannels; ++ChannelIndex)
		{
			auto& OutputBuffer = Buffers[ChannelIndex];
			OutputBuffer.Reset();
			OutputBuffer.AddZeroed(NumFramesToRequest);
			OutputBuffers[ChannelIndex] = OutputBuffer.GetData();
		}

		// Enqueue to ring buffer if some new - a bug in atom force us to get all rack channels buffered.
		const int32 NumPoppedFrames = FCriWareApi::criAtomExAsrRack_GetPcmDataFloat32((CriAtomExAsrRackId)RackID, (CriSint32)RackNumChannels, (CriSint32)NumFramesToRequest, OutputBuffers.GetData());
		if (NumPoppedFrames > 0)
		{
			const float RateRatio = (float)SampleRate / RackSampleRate;

			UE_LOG(LogCriWareAtom, VeryVerbose, TEXT("FRackToAudioSoundGenerator: Number of frames popped by Atom: %i"), NumPoppedFrames);
			AsrBuffer.EnqueueData(Buffers, NumChannelsToUse, NumFramesToRequest, RateRatio);
		}


		return AsrBuffer.PopData(NumSamples, OutAudio);
	}

	bool FRackToAudioSoundGenerator::IsFinished() const
	{
		return FCriWareApi::criAtomEx_IsInitialized() != CRI_TRUE;
	}

} // namespace

int32 UAtomToAudioComponent::InstanceCount = 0;

UAtomToAudioComponent::UAtomToAudioComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, Rack(nullptr)
	, SoundGenerator(MakeShared<Atom::FRackToAudioSoundGenerator, ESPMode::ThreadSafe>())
{
	PrimaryComponentTick.bCanEverTick = true;
	bTickInEditor = true;
	bAutoActivate = true;
}

void UAtomToAudioComponent::BeginPlay()
{
	Super::BeginPlay();

	InstanceCount++;
}

void UAtomToAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	InstanceCount--;

	Super::EndPlay(EndPlayReason);
}

FAtomRuntime* UAtomToAudioComponent::GetAtomRuntime() const
{
	// If the Synth component has a world, that means it was already registed with that world
	if (UWorld* World = GetWorld())
	{
		return FAtomRuntimeManager::GetAtomRuntimeRawFromWorld(World);
	}

	return nullptr;
}

bool UAtomToAudioComponent::Init(int32& SampleRate)
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return false;
	}

	if (InstanceCount > 1)
	{
		UE_LOG(LogCriWareAtom, Error, TEXT("More than one AtomToAudioComponent active. Sound routing is disabled"));
		return false;
	}

	if (FAtomRuntime* AtomRuntime = GetAtomRuntime())
	{
		if (UAtomRack* MainRack = AtomRuntime->GetMasterRack())
		{
			Rack = MainRack;
			NumChannels = FMath::Min(AUDIO_MIXER_MAX_OUTPUT_CHANNELS, MainRack->NumChannels);
			SampleRate = MainRack->SamplingRate;
			return true;
		}
	}

	return false;
}

ISoundGeneratorPtr UAtomToAudioComponent::CreateSoundGenerator(const FSoundGeneratorInitParams& InParams)
{
	if (Rack)
	{
		SoundGenerator->Initialize(InParams, 0, Rack->NumChannels, Rack->SamplingRate);
		return SoundGenerator;
	}

	return nullptr;
}