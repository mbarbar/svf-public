#include "SVFIR/Ast.h"
#include "SVFIR/TypedProgram.h"

#include "Input/Globals.h"
#include "Util/GeneralType.h"
#include "Util/NodeIDAllocator.h"

namespace SVF {

GlobalTable GlobalTable::assignIdsToGlobals(const SVFIR::TypedProgram &tp) {
    NodeIDAllocator *nia = NodeIDAllocator::get();

    Map<SVFIR::Name, IdPair> ids;

    for (const SVFIR::Function &fn : tp.program.functions) {
        assert(!ids.count(fn.id.name));
        ids.insert({fn.id.name, IdPair(nia->allocateValueId(), nia->allocateObjectId())});
    }

    for (const SVFIR::GlobalVar &gv : tp.program.globalVars) {
        assert(!ids.count(gv.id.name));
        ids.insert({gv.id.name, IdPair(nia->allocateValueId(), nia->allocateObjectId())});
    }

    return GlobalTable(ids);
}

}  // namespace SVF
