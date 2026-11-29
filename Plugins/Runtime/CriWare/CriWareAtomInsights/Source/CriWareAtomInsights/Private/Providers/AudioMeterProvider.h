
#pragma once

#include "Delegates/Delegate.h"
#include "HAL/Platform.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class FText;
struct FSlateColor;

namespace Atom::Insights
{
	struct FAudioMeterInfo
	{
		int32 NumChannels = 0;
		TArray<float> EnvelopeValues;

		// Peak-hold, linear amplitude, same units as EnvelopeValues. Comes straight from the
		// SDK's own bus analyzer (real hold/decay), fed by whoever populates EnvelopeValues.
		TArray<float> PeakHoldValues;
	};

	class FAudioMeterProvider
	{
	public:
		DECLARE_DELEGATE_FiveParams(FOnAddAudioMeter, const uint32 /*EntryId*/, const TSharedRef<FAudioMeterInfo>& /*AudioMeterInfo*/, const FText& /*Name*/, const FSlateColor& /*NameColor*/, bool /*bUseLevelMeterGrid*/);
		CRI_API inline static FOnAddAudioMeter OnAddAudioMeter;

		DECLARE_DELEGATE_OneParam(FOnRemoveAudioMeter, const uint32 /*EntryId*/);
		CRI_API inline static FOnRemoveAudioMeter OnRemoveAudioMeter;

		DECLARE_DELEGATE_ThreeParams(FOnUpdateAudioMeterInfo, const uint32 /*EntryId*/, const TSharedRef<FAudioMeterInfo>& /*AudioMeterInfo*/, const FText& /*Name*/);
		CRI_API inline static FOnUpdateAudioMeterInfo OnUpdateAudioMeterInfo;
	};
} // namespace

#undef CRI_API
