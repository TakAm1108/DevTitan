
#pragma once

#include "Cache/IAtomCachedMessage.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	namespace BookmarkMessageNames
	{
		extern CRI_API const FName Bookmark;
	};

	struct FBookmarkTraceMessage : public IAtomCachedMessage
	{
		CRI_API FBookmarkTraceMessage(double InTimestamp, const FString& InLabel);

		virtual uint64 GetID() const override { return 0; }
		virtual const FName GetMessageName() const override { return BookmarkMessageNames::Bookmark; }
		virtual CRI_API uint32 GetSizeOf() const override;
		virtual CRI_API FCacheWriteHandler GetCacheWriteHandler() const override;

		FString Label;
	};
} // namespace Atom::Insights

#undef CRI_API
