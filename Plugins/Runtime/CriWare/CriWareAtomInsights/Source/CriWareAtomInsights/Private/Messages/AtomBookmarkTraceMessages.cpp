
#include "Messages/AtomBookmarkTraceMessages.h"

#include "ProfilingDebugging/FormatArgsTrace.h"
#include "Runtime/Launch/Resources/Version.h"

// UE::Trace::FTraceWriter (Trace/TraceWriter.h) was introduced in UE5.8; below that the cache snapshot
// uses the engine's own trace snapshot mechanism instead, so no write handler is declared here.
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
#include "Trace/TraceWriter.h"
#endif

namespace Atom::Insights
{
	namespace BookmarkMessageNames
	{
		const FName Bookmark = "AtomInsightsBookmark";
	};

	FBookmarkTraceMessage::FBookmarkTraceMessage(double InTimestamp, const FString& InLabel)
		: Label(InLabel)
	{
		Timestamp = InTimestamp;
	}

	uint32 FBookmarkTraceMessage::GetSizeOf() const
	{
		uint32 MemorySize = sizeof(FBookmarkTraceMessage);

		MemorySize += Label.GetAllocatedSize();

		return MemorySize;
	}

#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
	FCacheWriteHandler FBookmarkTraceMessage::GetCacheWriteHandler() const
	{
		return {
			[](UE::Trace::FTraceWriter& Writer) -> uint32
			{
				// Declare and write BookmarkSpec (once for all bookmark messages)
				const uint32 SpecEventId = Writer.DeclareEvent(ANSITEXTVIEW("Misc"), ANSITEXTVIEW("BookmarkSpec"), UE::Trace::ETraceWriterEventFlags::ImportantNoSync)
					.Field(ANSITEXTVIEW("BookmarkPoint"), UE::Trace::ETraceWriterFieldType::Pointer)
					.Field(ANSITEXTVIEW("Line"),          UE::Trace::ETraceWriterFieldType::Int32)
					.Field(ANSITEXTVIEW("FormatString"),  UE::Trace::ETraceWriterFieldType::WideString)
					.Field(ANSITEXTVIEW("FileName"),      UE::Trace::ETraceWriterFieldType::AnsiString)
					.End();

				constexpr uint64 SyntheticBookmarkPoint = 1;

				Writer.WriteEvent(SpecEventId)
					.Field(ANSITEXTVIEW("BookmarkPoint"), SyntheticBookmarkPoint)
					.Field(ANSITEXTVIEW("Line"),          0)
					.Field(ANSITEXTVIEW("FormatString"),  TEXTVIEW("%s"))
					.Field(ANSITEXTVIEW("FileName"),      ANSITEXTVIEW("AtomInsightsBookmark"))
					.End();

				// Declare Bookmark event (written per cached bookmark message)
				return Writer.DeclareEvent(ANSITEXTVIEW("Misc"), ANSITEXTVIEW("Bookmark"))
					.Field(ANSITEXTVIEW("Cycle"),         UE::Trace::ETraceWriterFieldType::Uint64)
					.Field(ANSITEXTVIEW("BookmarkPoint"), UE::Trace::ETraceWriterFieldType::Pointer)
					.Field(ANSITEXTVIEW("FormatArgs"),    UE::Trace::ETraceWriterFieldType::Uint8 | UE::Trace::ETraceWriterFieldType::ArrayFlag)
					.Field(ANSITEXTVIEW("CallstackId"),   UE::Trace::ETraceWriterFieldType::Uint32)
					.End();
			},
			[](UE::Trace::FTraceWriter& Writer, uint32 EventId, const IAtomCachedMessage& BaseMsg, uint64 TimestampCycles)
			{
				const FBookmarkTraceMessage& Msg = static_cast<const FBookmarkTraceMessage&>(BaseMsg);

				uint8 FormatArgsBuffer[4096];
				const uint16 FormatArgsSize = FFormatArgsTrace::EncodeArguments(FormatArgsBuffer, *Msg.Label);

				constexpr uint64 SyntheticBookmarkPoint = 1;

				Writer.WriteEvent(EventId)
					.Field(ANSITEXTVIEW("Cycle"),         TimestampCycles)
					.Field(ANSITEXTVIEW("BookmarkPoint"), SyntheticBookmarkPoint)
					.Field(ANSITEXTVIEW("FormatArgs"),    TConstArrayView<uint8>(FormatArgsBuffer, FormatArgsSize))
					.Field(ANSITEXTVIEW("CallstackId"),   0u)
					.End();
			}
		};
	}
#else // ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
	// Unused below UE5.8: cache snapshots fall back to the engine's own trace snapshot mechanism
	// instead (see FTraceModule::SaveCacheSnapshot), which re-emits standard "Misc"/"Bookmark"
	// engine trace events directly rather than through the custom cache writer.
	FCacheWriteHandler FBookmarkTraceMessage::GetCacheWriteHandler() const
	{
		return {};
	}
#endif // ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
} // namespace Atom::Insights
