#include <cassert>
#include <functional>
#include <optional>
#include <vector>

#include "SVFIR/Ast.h"
#include "SVFIR/AstHelpers.h"
#include "SVFIR/ControlFlowGraph.h"
#include "SVFIR/DominatorTree.h"
#include "SVFIR/Index.h"
#include "SVFIR/Statements.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Variant.h"

#include "Input/Identifiers.h"
#include "Input/SVFIR.h"
#include "Input/Types.h"
#include "SVFValues/SVFVariables.h"
#include "SVFValues/SVFType.h"
#include "Util/Options.h"
#include "Util/SVFLoopAndDomInfo.h"

// TODO: don't reconstruct CFG fifty times.

namespace
{

using namespace SVF;

/// Whether this function is main.
/// TODO: this is not generic enough.
bool isProgramEntryFunction(const SVFIR::Function &fn)
{
    return fn.id.name == (SVF::Options::SVFMain() ? "svf.main" : "main");
}

/// Whether fn from a TypedProgram has a reachable return.
bool mayReturn(const SVFIR::Function &fn)
{
    if (fn.isOpaque()) { return true; }
    else
    {
        const SVFIR::ControlFlowGraph &cfg = SVFIR::ControlFlowGraph(fn.body.value());
        Set<SVFIR::Index> visited;
        const std::function<bool(const SVFIR::Index)> visit =
        [&visit, &visited, &cfg, &fn](const SVFIR::Index idx)
        {
            visited.insert(idx);
            const SVFIR::BasicBlock &bb = fn.body.value()[idx];
            if (SVFIR::is<SVFIR::RetStmt>(bb.stmts.back())) { return true; }
            else
            {
                for (const SVFIR::Index oidx : cfg.nodes[idx].outEdges)
                {
                    visit(oidx);
                }
            }

            return false;
        };
        return visit(cfg.entry());
    }
}

/// All functions who have had their address taken, that is, used in any way
/// except as the callee in a direct call.
Set<SVFIR::Name> addressTakenFunctions(const SVFIR::TypedProgram &tp)
{
    Set<SVFIR::Name> ats;

    Set<SVFIR::Name> fns;
    for (const SVFIR::Function &fn : tp.program.functions) { fns.insert(fn.id.name); }

    for (const SVFIR::GlobalVar &gv : tp.program.globalVars)
    {
        if (!gv.isOpaque())
        {
            for (const SVFIR::Id &id : SVFIR::valIds(gv.val.value()))
            {
                if (fns.count(id.name)) { ats.insert(id.name); }
            }
        }
    }

    for (const SVFIR::Function &fn : tp.program.functions)
    {
        if (!fn.isOpaque())
        {
            for (const SVFIR::BasicBlock &bb : fn.body.value())
            {
                for (const SVFIR::Statement &s : bb.stmts)
                {
                    if (SVFIR::is<SVFIR::CallStmt>(s))
                    {
                        // Remember we are excluding the callee for calls.
                        for (const SVFIR::Val &arg : SVFIR::get<SVFIR::CallStmt>(s).args)
                        {
                            for (const SVFIR::Id &id : SVFIR::valIds(arg))
                            {
                                if (fns.count(id.name)) { ats.insert(id.name); }
                            }
                        }
                    }
                    else
                    {
                        for (const SVFIR::Id &id : SVFIR::usedVars(s))
                        {
                            if (fns.count(id.name)) { ats.insert(id.name); }
                        }
                    }
                }
            }
        }
    }

    return ats;
}

/// All functions which have been called directly, i.e., used immediately as callee.
Set<SVFIR::Name> directlyCalledFunctions(const SVFIR::TypedProgram &tp)
{
    Set<SVFIR::Name> dcfns;

    Set<SVFIR::Name> fns;
    for (const SVFIR::Function &fn : tp.program.functions) { fns.insert(fn.id.name); }

    for (const SVFIR::Function &fn : tp.program.functions)
    {
        if (!fn.isOpaque())
        {
            for (const SVFIR::BasicBlock &bb : fn.body.value())
            {
                for (const SVFIR::Statement &s : bb.stmts)
                {
                    if (SVFIR::is<SVFIR::CallStmt>(s))
                    {
                        const SVFIR::PVal &maybeCallee = SVFIR::get<SVFIR::CallStmt>(s).callee;
                        if (SVFIR::is<SVFIR::Id>(maybeCallee))
                        {
                            const SVFIR::Id &callee = SVFIR::get<SVFIR::Id>(maybeCallee);
                            if (fns.count(callee.name)) { dcfns.insert(callee.name); }
                        }
                    }
                }
            }
        }
    }

    return dcfns;
}

/// Add the body, if any, from typed function fn to fobj as the SVF BasicBlockGraph to fobj.
void generateBasicBlockGraph(FunObjVar *fobj, const SVFIR::Function &fn)
{
    if (!fn.isOpaque())
    {
        Map<SVFIR::Index, SVFBasicBlock *> svfbbs;

        const SVFIR::ControlFlowGraph &cfg = SVFIR::ControlFlowGraph(fn.body.value());

        // Initialise blocks.
        for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
        {
            const SVFIR::BasicBlock &bb = fn.body.value()[bbi];
            SVFBasicBlock *svfbb = fobj->getBasicBlockGraph()->addBasicBlock(bb.id.name);
            svfbb->setFun(fobj);
            svfbbs[bbi] = svfbb;
        }

        for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
        {
            SVFBasicBlock *svfbb = svfbbs.at(bbi);

            // Add successors to blocks.
            for (const SVFIR::Index succ : cfg.nodes[bbi].outEdges)
            {
                svfbb->addSuccBasicBlock(svfbbs.at(succ));
            }

            // Add predecessors to blocks.
            for (const SVFIR::Index pred : cfg.nodes[bbi].inEdges)
            {
                svfbb->addPredBasicBlock(svfbbs.at(pred));
            }
        }

        const std::optional<SVFIR::Index> uniqueExit = cfg.uniqueExit();
        // TODO: actually do return unification.
        if (uniqueExit.has_value()) { fobj->setExitBlock(svfbbs[uniqueExit.value()]); }
        else
        {
            // No value means there are ZERO returns due to return unification.
            // For such functions we set the last block as the exit BB to ensure that
            // function that has a definition has an exit BB.
            // back() is okay here as SVFIR guarantees functions with definitions have
            // at least one block.
            fobj->setExitBlock(fobj->back());
        }
    }
}

/// Add dominator info, if any, from typed function fn to fobj as the SVF BasicBlockGraph to fobj.
void generateDomInfo(FunObjVar *fobj, const SVFIR::Function &fn)
{
    if (!fn.isOpaque())
    {
        const SVFIR::ControlFlowGraph &cfg = SVFIR::ControlFlowGraph(fn.body.value());
        const SVFIR::DominatorTree &dt = SVFIR::DominatorTree(cfg, SVFIR::DominatorTree::Kind::DOM);
        const SVFIR::DominatorTree &pdt = SVFIR::DominatorTree(cfg, SVFIR::DominatorTree::Kind::POSTDOM);

        SVFLoopAndDomInfo *ldi = fobj->getLoopAndDomInfo();
    }
}

}  // Anonymous namespace

namespace SVF
{

void Input::generateFunObjVarsInPAG(
    PAG *pag,
    const SVFIR::TypedProgram &tp,
    TypeCache &tc,
    const IdTable &idt
)
{
    assert(idt.functionIds.size() == tp.program.functions.size());

    Set<SVFIR::Name> atfns = addressTakenFunctions(tp);
    Set<SVFIR::Name> dcfns = directlyCalledFunctions(tp);

    for (SVFIR::Index i = 0; i < tp.program.functions.size(); ++i)
    {
        const SVFIR::Function &fn = tp.program.functions[i];
        const SVFIR::FnSig &sig = SVFIR::FnSig(fn);
        const SVFFunctionType *svfFnTy = tc.getSVFFunctionType(sig);
        const IdTable::IdPair &idp = idt.functionIds[i];

        ObjTypeInfo *foti = new ObjTypeInfo(
            svfFnTy, Options::MaxFieldLimit(), ObjTypeInfo::FUNCTION_OBJ);
        pag->addFunObjNode(idp.obj, foti, nullptr);
        FunObjVar *fobj = SVFUtil::cast<FunObjVar>(pag->getGNode(idp.obj));
        fobj->initFunObjVar(
            fn.isOpaque(),
            fn.isOpaque(), // ??
            atfns.count(fn.id.name),
            !atfns.count(fn.id.name) && !dcfns.count(fn.id.name) && !isProgramEntryFunction(fn),
            mayReturn(fn),
            fn.vararg,
            svfFnTy,
            new SVFLoopAndDomInfo,
            nullptr,
            new BasicBlockGraph,
            {},
            nullptr
        );
        // TODO: comment about realdeffun always being null, remove it later.

        generateBasicBlockGraph(fobj, fn);
        generateDomInfo(fobj, fn);
    }
}

}  // namespace SVF
