
#include "Cache/AtomCachedMessageChunk.h"

namespace Atom::Insights
{
	void FAtomCachedMessageChunk::AddMessageToChunk(const TSharedPtr<IAtomCachedMessage> Message)
    {
		if (!Message.IsValid())
		{
			return;
		}

		const double MessageTimestamp = Message->Timestamp;

		TSharedPtr<TraceServices::TPagedArray<TSharedPtr<IAtomCachedMessage>>>& CachedMessages = Messages.FindOrAdd(Message->GetMessageName(), MakeShared<TraceServices::TPagedArray<TSharedPtr<IAtomCachedMessage>>>(Allocator, 4096));
		if (CachedMessages->Num() == 0 || CachedMessages->Last()->Timestamp <= MessageTimestamp)
		{
			if (RangeStartTimestamp == INVALID_TIMESTAMP)
			{
				RangeStartTimestamp = MessageTimestamp;
			}

			if (RangeEndTimestamp < MessageTimestamp)
			{
				RangeEndTimestamp = MessageTimestamp;
			}

			CurrentChunkSize += Message->GetSizeOf();

			CachedMessages->EmplaceBack(Message);
		}
    }

	void FAtomCachedMessageChunk::ClearChunk()
	{
		Messages.Reset();
		CurrentChunkSize = 0u;

		RangeStartTimestamp = INVALID_TIMESTAMP;
		RangeEndTimestamp = INVALID_TIMESTAMP;
	}

	uint32 FAtomCachedMessageChunk::GetCurrentChunkSize() const
	{
		return CurrentChunkSize;
	}

	bool FAtomCachedMessageChunk::IsChunkFull() const
	{
		return CurrentChunkSize >= MaxChunkSize;
	}

	bool FAtomCachedMessageChunk::HasAnyData() const
	{
		return CurrentChunkSize > 0u;
	}

	const TMap<FName, TSharedPtr<FAtomCachedMessageChunk::TCachePagedArray>>& FAtomCachedMessageChunk::GetAllChunkMessages() const
	{
		return Messages;
	}

	bool FAtomCachedMessageChunk::TimestampIsInChunkRange(const double Timestamp) const
	{
		return FMath::IsWithin(Timestamp, RangeStartTimestamp, RangeEndTimestamp);
	}

	double FAtomCachedMessageChunk::GetChunkTimeRangeStart() const
	{
		return RangeStartTimestamp;
	}

	double FAtomCachedMessageChunk::GetChunkTimeRangeEnd() const
	{
		return RangeEndTimestamp;
	}
} // namespace
