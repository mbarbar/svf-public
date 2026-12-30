#ifndef GLOBALS_H
#define GLOBALS_H

#include "SVFIR/Ast.h"
#include "SVFIR/TypedProgram.h"

#include "Util/GeneralType.h"

namespace SVF {

struct GlobalTable {
    struct IdPair {
        const NodeID val;
        const NodeID obj;
        IdPair(const NodeID val, const NodeID obj) : val(val), obj(obj) { }
    };

    const Map<SVFIR::Name, IdPair> ids;

    GlobalTable(const Map<SVFIR::Name, IdPair> &ids) : ids(ids) { }

    /// Assigns via NodeIDAllocator::get().
    static GlobalTable assignIdsToGlobals(const SVFIR::TypedProgram &);
};

}  // namespace SVF

#endif  // GLOBALS_H
