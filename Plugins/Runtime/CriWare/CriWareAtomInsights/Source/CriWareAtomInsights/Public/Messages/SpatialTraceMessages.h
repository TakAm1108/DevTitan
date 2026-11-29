
#pragma once

#include "Trace/Analyzer.h"

#include "Cache/IAtomCachedMessage.h"
#include "Providers/AudioMeterProvider.h"
#include "Messages/AnalyzerMessageQueue.h"
#include "Views/TableDashboardViewFactory.h"

#if !WITH_EDITOR
#include "Common/PagedArray.h"
#include "TraceServices/Model/AnalysisSession.h"
#endif // !WITH_EDITOR

namespace Atom::Insights
{
	namespace SpatialMessageNames
	{
		extern const FName Position;
		extern const FName Volume;
		extern const FName Envelope;
	};

	struct FSpatialMessageBase : public IAtomCachedMessage
	{
		FSpatialMessageBase() = default;
		FSpatialMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint64 GetID() const override { return SourceID; };
		virtual uint32 GetSizeOf() const override { return sizeof(FSpatialMessageBase); };

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 SourceID = INDEX_NONE;
	};

	struct FSubmixLoadedMessage : public FSubmixMessageBase
	{
		FSubmixLoadedMessage() = default;
		FSubmixLoadedMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SubmixMessageNames::Loaded; }

		FString Name;
		int32 NumChannels = 0;
		bool bIsMainSubmix = false;
	};

	struct FSubmixAlivePingMessage : public FSubmixMessageBase
	{
		FSubmixAlivePingMessage() = default;
		FSubmixAlivePingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SubmixMessageNames::IsAlivePing; }

		FString Name;
		int32 NumChannels = 0;
		bool bIsMainSubmix = false;
	};

	struct FSubmixHasActivityMessage : public FSubmixMessageBase
	{
		FSubmixHasActivityMessage() = default;
		FSubmixHasActivityMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixHasActivityMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::HasActivity; }

		bool bHasActivity = false;
	};

	struct FSubmixEnvelopeFollowerEnabledMessage : public FSubmixMessageBase
	{
		FSubmixEnvelopeFollowerEnabledMessage() = default;
		FSubmixEnvelopeFollowerEnabledMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixEnvelopeFollowerEnabledMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::EnvelopeFollowerEnabled; }

		bool bEnvelopeFollowerEnabled = false;
	};

	struct FSubmixEnvelopeValuesMessage : public FSubmixMessageBase
	{
		FSubmixEnvelopeValuesMessage() = default;
		FSubmixEnvelopeValuesMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SubmixMessageNames::EnvelopeValues; }

		TArray<float> EnvelopeValues;
	};

	struct FSubmixUnloadedMessage : public FSubmixMessageBase
	{
		FSubmixUnloadedMessage() = default;
		FSubmixUnloadedMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixUnloadedMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::Unloaded; }

	};

	class FSubmixMessages
	{
		TAnalyzerMessageQueue<FSubmixLoadedMessage> LoadedMessages;
		TAnalyzerMessageQueue<FSubmixAlivePingMessage> AlivePingMessages;
		TAnalyzerMessageQueue<FSubmixHasActivityMessage> HasActivityMessages;
		TAnalyzerMessageQueue<FSubmixEnvelopeFollowerEnabledMessage> EnvelopeFollowerEnabledMessages;
		TAnalyzerMessageQueue<FSubmixEnvelopeValuesMessage> EnvelopeValuesMessages;
		TAnalyzerMessageQueue<FSubmixUnloadedMessage> UnloadedMessages;

		friend class FSubmixTraceProvider;
	};

#if !WITH_EDITOR
	struct FSpatialSessionCachedMessages
	{
		FSpatialSessionCachedMessages(TraceServices::IAnalysisSession& InSession)
			: LoadedCachedMessages(InSession.GetLinearAllocator(), 4096)
			, AlivePingCachedMessages(InSession.GetLinearAllocator(), 4096)
			, HasActivityCachedMessages(InSession.GetLinearAllocator(), 4096)
			, EnvelopeFollowerEnabledCachedMessages(InSession.GetLinearAllocator(), 4096)
			, EnvelopeValuesCachedMessages(InSession.GetLinearAllocator(), 4096)
			, UnloadedCachedMessages(InSession.GetLinearAllocator(), 4096)
		{

		}

		TraceServices::TPagedArray<FSubmixLoadedMessage> LoadedCachedMessages;
		TraceServices::TPagedArray<FSubmixAlivePingMessage> AlivePingCachedMessages;
		TraceServices::TPagedArray<FSubmixHasActivityMessage> HasActivityCachedMessages;
		TraceServices::TPagedArray<FSubmixEnvelopeFollowerEnabledMessage> EnvelopeFollowerEnabledCachedMessages;
		TraceServices::TPagedArray<FSubmixEnvelopeValuesMessage> EnvelopeValuesCachedMessages;
		TraceServices::TPagedArray<FSubmixUnloadedMessage> UnloadedCachedMessages;
	};
#endif // !WITH_EDITOR

	struct FSpatialDashboardEntry : public IObjectDashboardEntry
	{
		FSpatialDashboardEntry();
		FSpatialDashboardEntry(FSpatialDashboardEntry& Other); // Copy constructor - make sure we take a deep copy of FAudioMeterInfo

		virtual ~FSpatialDashboardEntry() = default;

		FSpatialDashboardEntry& operator=(const FSpatialDashboardEntry& Other);

		virtual FText GetDisplayName() const override 
		{
			if (FSoftObjectPath(Name).IsSubobject())
			{
				return FText::FromString(FSoftObjectPath(Name).GetAssetName() + TEXT(":") + FSoftObjectPath(Name).GetSubPathString());
			}
			return FText::FromString(FSoftObjectPath(Name).GetAssetName());
		}
		virtual const UObject* GetObject() const override { return FSoftObjectPath(Name).ResolveObject(); }
		virtual UObject* GetObject() override { return FSoftObjectPath(Name).ResolveObject(); }
		virtual bool IsValid() const override { return SourceID != static_cast<uint32>(INDEX_NONE); }

		uint32 SourceID = INDEX_NONE;
		double Timestamp = 0.0;

		FString Name;
		FVector Position;
		float Volume;
		float Enveloppe;
		bool bIsAvtive;
	};
} // namespace
