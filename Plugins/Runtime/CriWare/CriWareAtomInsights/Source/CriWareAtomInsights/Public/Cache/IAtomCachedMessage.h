
#pragma once 

#include "Templates/SharedPointer.h"
#include "Trace/Analyzer.h"
#include "TraceWriter/CacheWriteHandler.h"

namespace Atom::Insights
{
	class IAtomCachedMessage
	{
	public:
		virtual ~IAtomCachedMessage() = default;

		virtual uint32 GetSizeOf() const = 0;
		virtual uint64 GetID() const = 0;
		virtual const FName GetMessageName() const = 0;

		// Override to return a declare/write handler pair so this message type is included
		// when exporting the Atom Insights cache to a custom .utrace file via SaveCacheSnapshot().
		// See existing implementations in AudioInsights/Private/Messages/ (Epic's engine module) for examples.
		virtual FCacheWriteHandler GetCacheWriteHandler() const { return {}; }

		double Timestamp = 0.0;
	};
} // namespace

// Cacheable messages must inherit from IAtomCachedMessage and have a constructor that takes in a FOnEventContext argument
template<typename T>
concept TIsAtomCacheableMessage = std::is_base_of_v<Atom::Insights::IAtomCachedMessage, T> 
							  && requires (const UE::Trace::IAnalyzer::FOnEventContext& Context) { T(Context); };