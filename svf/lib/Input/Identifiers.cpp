#include <optional>
#include <vector>

#include "SVFIR/Ast.h"
#include "SVFIR/Index.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Statements.h"

#include "Input/Identifiers.h"
#include "Util/NodeIDAllocator.h"

namespace SVF
{

IdTable assignIds(const SVFIR::TypedProgram &tp)
{
    NodeIDAllocator *nia = NodeIDAllocator::get();

    std::vector<IdTable::IdPair> fnIds;
    std::vector<IdTable::IdPair> gvIds;
    std::vector<Map<SVFIR::Name, NodeID>> lvIds;

    for (SVFIR::Index i = 0; i < tp.program.globalVars.size(); ++i)
    {
        gvIds.push_back({nia->allocateValueId(), nia->allocateObjectId()});
    }

    for (SVFIR::Index i = 0; i < tp.program.functions.size(); ++i)
    {
        fnIds.push_back({nia->allocateValueId(), nia->allocateObjectId()});
        Map<SVFIR::Name, NodeID> &fnLvIds = lvIds.emplace_back();

        const SVFIR::Function &fn = tp.program.functions[i];
        for (const SVFIR::Param &p : fn.params)
        {
            assert(!fnLvIds.count(p.id.name));
            fnLvIds.insert({p.id.name, nia->allocateValueId()});
        }

        if (!fn.isOpaque())
        {
            for (const SVFIR::BasicBlock &bb : fn.body.value())
            {
                for (const SVFIR::Statement &s : bb.stmts)
                {
                    const std::optional<SVFIR::Id> iv = SVFIR::introducedVar(s);
                    if (iv.has_value())
                    {
                        assert(!fnLvIds.count(iv.value().name));
                        fnLvIds.insert({iv.value().name, nia->allocateValueId()});
                    }
                }
            }
        }
    }

    return IdTable(fnIds, gvIds, lvIds);
}

}  // namespace SVF
