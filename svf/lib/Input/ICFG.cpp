#include <functional>

#include "SVFIR/Ast.h"
#include "SVFIR/Index.h"
#include "SVFIR/Span.h"
#include "SVFIR/Statements.h"
#include "SVFIR/TypedProgram.h"

#include "Graphs/ICFG.h"
#include "Input/SVFIR.h"

namespace
{
using namespace SVF;

struct FnBorder
{
    FunEntryICFGNode *const &entry;
    FunExitICFGNode *const &exit;
    FnBorder(FunEntryICFGNode *const &entry, FunExitICFGNode *const &exit)
    : entry(entry), exit(exit) { }
};

// TODO: this will probably be slow and needs to be cached earlier.
SVFBasicBlock *getSVFBasicBlock(const FunObjVar *fobj, const SVFIR::Name &name)
{
    const BasicBlockGraph *bbg = fobj->getBasicBlockGraph();
    for (auto it = bbg->begin(); it != bbg->end(); ++it)
    {
        if (it->second->getName() == name) { return it->second; }
    }
    assert(false && "completely broken");
}

}  // Anonymous namespace

namespace SVF
{

std::vector<std::vector<std::vector<ICFGNode *>>> Input::buildICFGFromSVFIR(
    ICFG *icfg,
    const SVFIR::TypedProgram &tp,
    TypeCache &tc,
    const Map<SVFIR::Name, FunObjVar *> &fobjs
)
{
    // Associated call-return ICFG nodes.
    Map<CallICFGNode *, RetICFGNode *> rets;

    // This is local to this function just to be a friend with ICFG. TODO: Probably move it.
    const std::function<ICFGNode *(SVFBasicBlock *, const SVFIR::Statement &)> addBlockICFGNode =
    [&tc, &fobjs, icfg, &rets](SVFBasicBlock *svfbb, const SVFIR::Statement &stmt)
    {
        // TODO: intrinsics etc.
        if (SVFIR::is<SVFIR::CallStmt>(stmt))
        {
            const SVFIR::CallStmt &call = SVFIR::get<SVFIR::CallStmt>(stmt);
            const SVFIR::Type &retType = call.tid.has_value()
                ? call.tid.value().type
                : SVFIR::VoidType(SVFIR::FAB_SPAN);  // TODO gross

            FunObjVar *callee = nullptr;
            if (SVFIR::is<SVFIR::Id>(call.callee))
            {
                // For direct calls there will be a fobj, otherwise it is a local/non-function global.
                const auto fobj = fobjs.find(SVFIR::get<SVFIR::Id>(call.callee).name);
                if (fobj != fobjs.cend()) { callee = fobj->second; }
            }

            CallICFGNode *callNode = icfg->addCallICFGNode(
                svfbb, tc.getSVFType(retType), callee, callee ? callee->isVarArg() : false,
                // TODO: vcall stuff
                false, 0, ""
            );

            RetICFGNode *retNode = icfg->addRetICFGNode(callNode);
            rets.insert({callNode, retNode});

            svfbb->addICFGNode(callNode);
            // TODO: does ret never get added?
            // svfbb->addICFGNode(callNode);

            return static_cast<ICFGNode *>(callNode);
        }
        else
        {
            ICFGNode *node = icfg->addIntraICFGNode(svfbb, SVFIR::is<SVFIR::RetStmt>(stmt));
            svfbb->addICFGNode(node);
            return node;
        }
    };

    // The unique global ICFGNode at the entry of a program (before main).
    GlobalICFGNode *globalNode = icfg->addGlobalICFGNode(new GlobalICFGNode(icfg->totalICFGNode++));

    // Create function entry and exit nodes.
    Map<SVFIR::Name, FnBorder> fnBorders;
    for (const SVFIR::Function &fn : tp.program.functions)
    {
        if (!fn.isOpaque())
        {
            const FunObjVar *fobj = fobjs.at(fn.id.name);
            FunEntryICFGNode *entry = icfg->addFunEntryICFGNode(fobj);
            FunExitICFGNode *exit = icfg->addFunExitICFGNode(fobj);
            fnBorders.insert({fn.id.name, FnBorder(entry, exit)});

            // Function entry.
            // TODO: do we need to account for intrinsics?
            const SVFIR::BasicBlock &firstBlock = fn.body.value().front();
            const SVFIR::Statement &firstStmt = firstBlock.stmts.front();
            icfg->addIntraEdge(
                entry,
                addBlockICFGNode(getSVFBasicBlock(fobj, firstBlock.id.name), firstStmt)
            );
            // TODO: visited, worklist
        }
    }

    // Function index -> (Basic block index -> (statement index (in BB) -> ICFG node)).
    std::vector<std::vector<std::vector<ICFGNode *>>> icfgNodes;

    // Create nodes for statements.
    for (const SVFIR::Function &fn : tp.program.functions)
    {
        if (!fn.isOpaque())
        {
            if (isProgramEntryFunction(fn))
            {
                // TODO: non-opaqueness.
                icfg->addICFGEdge(new IntraCFGEdge(globalNode, fnBorders.at(fn.id.name).entry));
            }

            const FunObjVar *fobj = fobjs.at(fn.id.name);

            // Basic block names -> index within function.
            Map<SVFIR::Name, SVFIR::Index> blockIndices;
            for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
            {
                blockIndices.insert({fn.body.value()[bbi].id.name, bbi});
            }

            // Create a node for every instruction.
            std::vector<std::vector<ICFGNode *>> &fnIcfgNodes = icfgNodes.emplace_back();
            for (const SVFIR::BasicBlock &bb : fn.body.value())
            {
                fnIcfgNodes.emplace_back();
                SVFBasicBlock *svfbb = getSVFBasicBlock(fobj, bb.id.name);
                for (const SVFIR::Statement &stmt : bb.stmts)
                {
                    fnIcfgNodes.back().push_back(addBlockICFGNode(svfbb, stmt));
                }
            }

            // Connect said nodes together.
            for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
            {
                const SVFIR::BasicBlock &bb = fn.body.value()[bbi];
                for (SVFIR::Index si = 0; si < bb.stmts.size(); ++si)
                {
                    const SVFIR::Statement &stmt = bb.stmts[si];
                    ICFGNode *stmtNode = fnIcfgNodes[bbi][si];
                    if (SVFIR::isTerminatingStmt(stmt))
                    {
                        if (SVFIR::is<SVFIR::RetStmt>(stmt))
                        {
                            icfg->addIntraEdge(stmtNode, fnBorders.at(fn.id.name).exit);
                        }
                        else if (SVFIR::is<SVFIR::BrStmt>(stmt))
                        {
                            const SVFIR::Name &target = SVFIR::get<SVFIR::BrStmt>(stmt).target.name;
                            ICFGNode *nextStmtNode = fnIcfgNodes[blockIndices.at(target)][0];
                            icfg->addIntraEdge(stmtNode, nextStmtNode);
                        }
                        else
                        {
                            assert(SVFIR::is<SVFIR::BrifStmt>(stmt));
                            const SVFIR::BrifStmt &brif = SVFIR::get<SVFIR::BrifStmt>(stmt);
                            ICFGNode *ifStmtNode = fnIcfgNodes[blockIndices.at(brif.ifTarget.name)][0];
                            ICFGNode *elseStmtNode = fnIcfgNodes[blockIndices.at(brif.elseTarget.name)][0];
                            // TODO: is the 1/0 right?
                            icfg->addConditionalIntraEdge(stmtNode, ifStmtNode, 1);
                            icfg->addConditionalIntraEdge(stmtNode, elseStmtNode, 0);
                        }

                    }
                    else
                    {
                        // Not terminating so si <= size() - 2.
                        ICFGNode *nextStmtNode = fnIcfgNodes[bbi][si + 1];
                        if (SVFIR::is<SVFIR::CallStmt>(stmt))
                        {
                            CallICFGNode *call = SVFUtil::dyn_cast<CallICFGNode>(stmtNode);
                            assert(call != nullptr);
                            icfg->addIntraEdge(rets.at(call), nextStmtNode);
                        }
                        else { icfg->addIntraEdge(stmtNode, nextStmtNode); }
                    }
                }
            }
        }
    }

    return icfgNodes;
}

}  // namespace SVF
