
#include "Views/AtomSignalFlowNodes.h"

#include "Messages/AtomSignalFlowTraceMessages.h"

namespace Atom::Insights
{
	FSignalFlowEntryKey FSignalFlowEntryNode::GetEntryKey() const
	{
		ensure(Entry.IsValid());
		return Entry.IsValid() ? Entry->GetSignalFlowEntryKey() : FSignalFlowEntryKey();
	}

	void ISignalFlowNode::ResetOrderID()
	{
		PreviousNodeOrderID = NodeOrderID;
		NodeOrderID = INVALID_NODE_ORDER_ID;
	}
} // namespace
