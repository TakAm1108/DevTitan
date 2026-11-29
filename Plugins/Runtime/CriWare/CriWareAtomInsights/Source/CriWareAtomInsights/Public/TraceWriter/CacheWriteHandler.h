
#pragma once

#include "Templates/Function.h"

namespace UE::Trace
{
	class FTraceWriter;
} // namespace UE::Trace

namespace Atom::Insights
{
	class IAtomCachedMessage;

	struct FCacheWriteHandler
	{
		using FDeclareEventFunc = TFunction<uint32(UE::Trace::FTraceWriter& Writer)>;
		using FWriteEventFunc   = TFunction<void(UE::Trace::FTraceWriter& Writer, uint32 EventId, const IAtomCachedMessage& Message, uint64 TimestampCycles)>;

		FDeclareEventFunc DeclareEvent;
		FWriteEventFunc WriteEvent;

		bool IsValid() const { return DeclareEvent && WriteEvent; }
	};
} // namespace Atom::Insights
