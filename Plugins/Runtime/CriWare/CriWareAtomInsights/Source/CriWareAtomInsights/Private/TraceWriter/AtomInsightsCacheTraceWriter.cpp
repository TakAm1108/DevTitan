
#include "TraceWriter/AtomInsightsCacheTraceWriter.h"

#include "CriWareAtomInsightsLog.h"
#include "Runtime/Launch/Resources/Version.h"

// UE::Trace::FTraceWriter (Trace/TraceWriter.h, Trace/OutDataStream.h) was introduced in UE5.8;
// prior to that, SaveCacheSnapshot() falls back to the engine's own trace snapshot mechanism
// instead (see FTraceModule::SaveCacheSnapshot), so this writer is unused below 5.8.
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8

#include "BuildSettings.h"
#include "Cache/AtomCachedMessageChunk.h"
#include "Cache/AtomInsightsCacheManager.h"
#include "Misc/App.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "Trace/OutDataStream.h"
#include "Trace/TraceWriter.h"
#include "TraceWriter/CacheWriteHandler.h"

namespace Atom::Insights
{
	namespace FAtomInsightsCacheTraceWriterPrivate
	{
		struct FResolvedHandler
		{
			FCacheWriteHandler Handler;
			uint32 EventId = 0;
		};

		struct FFrameEventContext
		{
			uint32 GameThreadId      = 0;
			uint32 BeginFrameEventId = 0;
			uint32 EndFrameEventId   = 0;
		};

		struct FTimestampContext
		{
			double CacheStartTimestamp = 0.0;
			uint64 BaseTimestamp       = 0;
			uint64 TimeFrequency       = 0;
		};

		uint64 CacheTimestampToTraceCycles(double InTimestampSeconds, const FTimestampContext& InContext)
		{
			const double SecondsFromCacheStart = FMath::Max(0.0, InTimestampSeconds - InContext.CacheStartTimestamp);
			return InContext.BaseTimestamp + static_cast<uint64>(SecondsFromCacheStart * InContext.TimeFrequency);
		}

		TMap<FName, FResolvedHandler> DeclareAtomEvents(UE::Trace::FTraceWriter& InWriter, const FAtomInsightsCacheManager& InCacheManager)
		{
			TMap<FName, FResolvedHandler> Handlers;

			for (const auto& [MessageName, Message] : InCacheManager.GetMessageTypeRegistry())
			{
				FCacheWriteHandler Handler = Message->GetCacheWriteHandler();

				if (Handler.IsValid())
				{
					const uint32 EventId = Handler.DeclareEvent(InWriter);
					Handlers.Emplace(MessageName, FResolvedHandler{ MoveTemp(Handler), EventId });
				}
			}

			return Handlers;
		}

		FFrameEventContext DeclareFrameEvents(UE::Trace::FTraceWriter& InWriter)
		{
			FFrameEventContext Context;

			Context.GameThreadId = InWriter.RegisterThread(ANSITEXTVIEW("GameThread"));

			Context.BeginFrameEventId = InWriter.DeclareEvent(ANSITEXTVIEW("Misc"), ANSITEXTVIEW("BeginFrame"))
				.Field(ANSITEXTVIEW("Cycle"),     UE::Trace::ETraceWriterFieldType::Uint64)
				.Field(ANSITEXTVIEW("FrameType"), UE::Trace::ETraceWriterFieldType::Uint8)
				.End();

			Context.EndFrameEventId = InWriter.DeclareEvent(ANSITEXTVIEW("Misc"), ANSITEXTVIEW("EndFrame"))
				.Field(ANSITEXTVIEW("Cycle"),     UE::Trace::ETraceWriterFieldType::Uint64)
				.Field(ANSITEXTVIEW("FrameType"), UE::Trace::ETraceWriterFieldType::Uint8)
				.End();

			return Context;
		}

		void WriteDiagnosticsSessionEvent(UE::Trace::FTraceWriter& InWriter)
		{
			constexpr int32 InstanceIdSize = 4;

			FGuid InstanceGuid = FApp::GetInstanceId();
			uint32 InstanceId[InstanceIdSize];

			for (int32 Index = 0; Index < InstanceIdSize; ++Index)
			{
				InstanceId[Index] = InstanceGuid[Index];
			}

			const uint32 Session2EventId = InWriter.DeclareDiagnosticsSession2Event();

			InWriter.SetCurrentThreadImportants();

			InWriter.WriteEvent(Session2EventId)
				.Field(ANSITEXTVIEW("ConfigurationType"), static_cast<uint8>(FApp::GetBuildConfiguration()))
				.Field(ANSITEXTVIEW("TargetType"), static_cast<uint8>(FApp::GetBuildTargetType()))
				.Field(ANSITEXTVIEW("Changelist"), BuildSettings::GetCurrentChangelist())
				.Field(ANSITEXTVIEW("InstanceId"), TConstArrayView<uint32>(InstanceId, InstanceIdSize))
				.Field(ANSITEXTVIEW("Platform"), FAnsiStringView(UE_STRINGIZE(UBT_COMPILED_PLATFORM)))
				.Field(ANSITEXTVIEW("AppName"), UE_APP_NAME)
				.Field(ANSITEXTVIEW("ProjectName"), FApp::GetProjectName())
				.Field(ANSITEXTVIEW("Branch"), FStringView(*FApp::GetBranchName()))
				.Field(ANSITEXTVIEW("BuildVersion"), FApp::GetBuildVersion())
				.Field(ANSITEXTVIEW("EngineVersion"), BuildSettings::GetEngineVersionString())
				.End();
		}

		void WriteFrameEvents(UE::Trace::FTraceWriter& InWriter, const FAtomInsightsCacheManager& InCacheManager, const FFrameEventContext& InFrameContext, const FTimestampContext& InTimestampContext)
		{
			if (InTimestampContext.TimeFrequency == 0)
			{
				return;
			}

			const uint64 CacheDurationCycles = static_cast<uint64>(InCacheManager.GetCacheDuration() * InTimestampContext.TimeFrequency);
			constexpr uint64 FrameIntervalMs = 16; // ~60fps synthetic frame interval
			const uint64 FrameDuration = (FrameIntervalMs * InTimestampContext.TimeFrequency) / 1000;

			if (FrameDuration == 0)
			{
				return;
			}
			const uint8 GameFrameType  = static_cast<uint8>(TraceFrameType_Game);

			InWriter.SetCurrentThread(InFrameContext.GameThreadId);

			for (uint64 Offset = 0; Offset < CacheDurationCycles; Offset += FrameDuration)
			{
				const uint64 Duration = FMath::Min(FrameDuration, CacheDurationCycles - Offset);

				InWriter.WriteEvent(InFrameContext.BeginFrameEventId)
					.Field(0, InTimestampContext.BaseTimestamp + Offset)
					.Field(1, GameFrameType)
					.End();

				InWriter.WriteEvent(InFrameContext.EndFrameEventId)
					.Field(0, InTimestampContext.BaseTimestamp + Offset + Duration)
					.Field(1, GameFrameType)
					.End();
			}
		}

		void WriteAtomEvents(UE::Trace::FTraceWriter& InWriter, const FAtomInsightsCacheManager& InCacheManager, const TMap<FName, FResolvedHandler>& InHandlers, const FTimestampContext& InTimestampContext)
		{
			uint32 TotalMessagesWritten = 0;
			TSet<FName> UnhandledMessageTypes;

			for (uint32 ChunkIndex = 0; ChunkIndex < InCacheManager.GetNumUsedChunks(); ++ChunkIndex)
			{
				const FAtomCachedMessageChunk* const Chunk = InCacheManager.GetChunk(ChunkIndex);

				if (Chunk == nullptr || !Chunk->HasAnyData())
				{
					continue;
				}

				for (const auto& [MessageName, MessageArray] : Chunk->GetAllChunkMessages())
				{
					const FResolvedHandler* ResolvedHandler = InHandlers.Find(MessageName);

					if (ResolvedHandler == nullptr)
					{
						UnhandledMessageTypes.Emplace(MessageName);
						continue;
					}

					for (uint64 MessageIndex = 0; MessageIndex < MessageArray->Num(); ++MessageIndex)
					{
						const TSharedPtr<IAtomCachedMessage>& AtomCachedMessage = (*MessageArray)[MessageIndex];

						if (AtomCachedMessage.IsValid())
						{
							const uint64 TimestampCycles = CacheTimestampToTraceCycles(AtomCachedMessage->Timestamp, InTimestampContext);

							ResolvedHandler->Handler.WriteEvent(InWriter, ResolvedHandler->EventId, *AtomCachedMessage, TimestampCycles);
							++TotalMessagesWritten;
						}
					}
				}
			}

			UE_LOG(LogCriWareAtomInsights, Log, TEXT("Atom events written: %u, unhandled message types: %d"), TotalMessagesWritten, UnhandledMessageTypes.Num());
		}
	} // namespace FAtomInsightsCacheTraceWriterPrivate

	bool FAtomInsightsCacheTraceWriter::WriteCacheToFile(const FAtomInsightsCacheManager& InCacheManager, const FString& InFilePath)
	{
		using namespace FAtomInsightsCacheTraceWriterPrivate;

		// Setup data stream
		UE::Trace::FFileOutDataStream DataStream;

		if (!DataStream.Open(*InFilePath))
		{
			UE_LOG(LogCriWareAtomInsights, Warning, TEXT("Failed to open file for cache trace writing: %s"), *InFilePath);
			return false;
		}

		// Setup writer
		UE::Trace::FTraceWriter Writer(DataStream);
		Writer.Begin();

		// Setup timestamp conversion context
		const FTimestampContext TimestampContext
		{
			.CacheStartTimestamp = InCacheManager.GetCacheStartTimeStamp(),
			.BaseTimestamp       = Writer.GetStartTime(),
			.TimeFrequency       = Writer.GetTimeFrequency()
		};

		// Declare events
		FFrameEventContext FrameEventContext = DeclareFrameEvents(Writer);

		TMap<FName, FResolvedHandler> Handlers = DeclareAtomEvents(Writer, InCacheManager);

		if (Handlers.IsEmpty())
		{
			UE_LOG(LogCriWareAtomInsights, Warning, TEXT("No messages registered cache write handlers. Nothing to write."));
			Writer.End();

			return false;
		}

		// Write events
		WriteDiagnosticsSessionEvent(Writer);
		WriteFrameEvents(Writer, InCacheManager, FrameEventContext, TimestampContext);
		WriteAtomEvents(Writer, InCacheManager, Handlers, TimestampContext);

		Writer.End();

		UE_LOG(LogCriWareAtomInsights, Log, TEXT("Cache trace written to %s"), *InFilePath);

		return true;
	}

} // namespace Atom::Insights

#else // ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8

namespace Atom::Insights
{
	bool FAtomInsightsCacheTraceWriter::WriteCacheToFile(const FAtomInsightsCacheManager& InCacheManager, const FString& InFilePath)
	{
		// Unused below UE5.8: FTraceModule::SaveCacheSnapshot() uses the engine's own trace
		// snapshot mechanism instead (FTraceAuxiliary::WriteSnapshot / ITraceControllerCommands::SnapshotFile).
		return false;
	}
} // namespace Atom::Insights

#endif // ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
