
#pragma once

#include "Containers/UnrealString.h"
#include "HAL/Platform.h"

namespace UE::Trace
{
	class FTraceWriter;
} // namespace UE::Trace

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FAtomInsightsCacheManager;

	class FAtomInsightsCacheTraceWriter
	{
	public:
		CRI_API static bool WriteCacheToFile(const FAtomInsightsCacheManager& InCacheManager, const FString& InFilePath);
	};
} // namespace Atom::Insights

#undef CRI_API
