#ifndef IDENTIFIERS_H
#define IDENTIFIERS_H

#include <vector>

#include "SVFIR/Ast.h"
#include "SVFIR/Index.h"
#include "SVFIR/TypedProgram.h"

#include "Util/GeneralType.h"

namespace SVF
{

struct IdTable
{
    struct IdPair {
        const NodeID val;
        const NodeID obj;
        IdPair(const NodeID &val, const NodeID &obj) : val(val), obj(obj) { }
    };

    /// Function (position) -> its (value ID, object ID).
    const std::vector<IdPair> functionIds;
    /// Global variable (position) -> its (value ID, object ID).
    const std::vector<IdPair> globalVarIds;
    /// Function (position) -> (variable name -> its ID).
    const std::vector<Map<SVFIR::Name, NodeID>> localVarIds;

    IdTable(
        const std::vector<IdPair> functionIds,
        const std::vector<IdPair> globalVarIds,
        const std::vector<Map<SVFIR::Name, NodeID>> localVarIds
    ) :
        functionIds(functionIds),
        globalVarIds(globalVarIds),
        localVarIds(localVarIds)
    { }
};

IdTable assignIds(const SVFIR::TypedProgram &);

}  // namespace SVF

#endif // IDENTIFIERS_H
