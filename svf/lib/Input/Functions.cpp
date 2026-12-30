#include <cassert>
#include <functional>
#include <optional>
#include <vector>

#include "SVFIR/Ast.h"
#include "SVFIR/AstHelpers.h"
#include "SVFIR/ControlFlowGraph.h"
#include "SVFIR/Dominance.h"
#include "SVFIR/Index.h"
#include "SVFIR/Statements.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Variant.h"

#include "Input/Globals.h"
#include "Input/SVFIR.h"
#include "Input/Types.h"
#include "SVFValues/SVFVariables.h"
#include "SVFValues/SVFType.h"
#include "Util/Options.h"
#include "Util/SVFLoopAndDomInfo.h"

namespace
{

using namespace SVF;

/// Whether fn from a TypedProgram has a reachable return.
bool mayReturn(const SVFIR::Function &fn)
{
    if (fn.isOpaque()) { return true; }
    else
    {
        const SVFIR::ControlFlowGraph &cfg = fn.cfg.value();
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
                        const SVFIR::Val &maybeCallee = SVFIR::get<SVFIR::CallStmt>(s).callee;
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
Map<SVFIR::Index, SVFBasicBlock *> generateBasicBlockGraph(FunObjVar *fobj, const SVFIR::Function &fn)
{
    Map<SVFIR::Index, SVFBasicBlock *> svfbbs;
    if (!fn.isOpaque())
    {
        const SVFIR::ControlFlowGraph &cfg = fn.cfg.value();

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

    return svfbbs;
}

/// Add dominator info, if any, from typed function fn to fobj as the SVF BasicBlockGraph to fobj.
void generateDomInfo(
    FunObjVar *fobj, const SVFIR::Function &fn, const Map<SVFIR::Index, SVFBasicBlock *> &svfbbs
)
{
    if (!fn.isOpaque())
    {
        const SVFIR::ControlFlowGraph &cfg = fn.cfg.value();
        const SVFIR::Dominance &dom = cfg.dominance(SVFIR::Dominance::Kind::DOM);
        const SVFIR::Dominance &pdom = cfg.dominance(SVFIR::Dominance::Kind::POSTDOM);

        SVFLoopAndDomInfo *ldi = fobj->getLoopAndDomInfo();

        // Set frontiers. From Index -> Frontier<Index> to SVFBB -> Frontier<SVFBB>.
        for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
        {
            Set<const SVFBasicBlock *> &frontier = ldi->getDomFrontierMap()[svfbbs.at(bbi)];
            for (const SVFIR::Index fi : dom.frontiers[bbi]) { frontier.insert(svfbbs.at(fi)); }
        }

        // Set reachable blocks.
        // Everything in the dominator tree is reachable.
        std::vector<const SVFBasicBlock *> reachableBlocks;
        std::function<void(const SVFIR::Dominance::Node &)> addReachables =
        [&reachableBlocks, &svfbbs, &addReachables](const SVFIR::Dominance::Node &n)
        {
            reachableBlocks.push_back(svfbbs.at(n.id));
            for (const SVFIR::Dominance::Node &c : n.children) { addReachables(c); }
        };
        addReachables(dom.tree);
        ldi->setReachableBBs(reachableBlocks);

        // Set dominator tree nodes.
        // Unreachable blocks are intentionally excluded. TODO: correct?
        std::function<void(const SVFIR::Dominance::Node &)> addDom =
        [&ldi, &svfbbs, &addDom](const SVFIR::Dominance::Node &n)
        {
            SVFLoopAndDomInfo::BBSet& children = ldi->getDomTreeMap()[svfbbs.at(n.id)];
            for (const SVFIR::Dominance::Node &c : n.children)
            {
                children.insert(svfbbs.at(c.id));
                addDom(c);
            }
        };
        addDom(dom.tree);

        // Set post-dominator tree nodes, levels, and idoms.
        std::function<void(const SVFIR::Dominance::Node &, const u32_t)> addPostDom =
        [&ldi, &svfbbs, &pdom, &addPostDom](const SVFIR::Dominance::Node &n, const u32_t level)
        {
            SVFBasicBlock *svfbbn = svfbbs.at(n.id);
            ldi->getBBPDomLevel()[svfbbn] = level;

            const std::optional<SVFIR::Index> idom = pdom.idom(n.id);
            ldi->getBB2PIdom()[svfbbn] = idom.has_value() ? svfbbs.at(idom.value()) : NULL;

            SVFLoopAndDomInfo::BBSet& children = ldi->getPostDomTreeMap()[svfbbs.at(n.id)];
            for (const SVFIR::Dominance::Node &c : n.children)
            {
                children.insert(svfbbs.at(c.id));
                addPostDom(c, level + 1);
            }
        };
        addPostDom(dom.tree, 0);

        const SVFIR::LoopForest &lf = cfg.loops();
        for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi) {
            // BB2Loop has keys from their innermost loop to values in the same
            // loop but not necessarily in *their* innermost loop.
            const std::optional<SVFIR::Loop> &loop = lf.innermostLoop(bbi);
            if (loop.has_value()) {
                const SVFBasicBlock *svfbb = svfbbs.at(bbi);
                for (const SVFIR::Loop::Block &blk : loop.value().blocks) {
                    if (blk.id != bbi) {
                        ldi->addToBB2LoopMap(svfbb, svfbbs.at(blk.id));
                    }
                }
            }
        }
    }
}

}  // Anonymous namespace

namespace SVF
{

Map<SVFIR::Name, FunObjVar *> Input::generateFunObjVarsInPAG(
    PAG *pag,
    const SVFIR::TypedProgram &tp,
    TypeCache &tc,
    const GlobalTable &gt
)
{
    Map<SVFIR::Name, FunObjVar *> fobjs;

    Set<SVFIR::Name> atfns = addressTakenFunctions(tp);
    Set<SVFIR::Name> dcfns = directlyCalledFunctions(tp);

    for (SVFIR::Index i = 0; i < tp.program.functions.size(); ++i)
    {
        const SVFIR::Function &fn = tp.program.functions[i];
        const SVFFunctionType *svfFnTy = tc.getSVFFunctionType(fn.sig);
        const NodeID fobjId = gt.ids.at(fn.id.name).obj;

        ObjTypeInfo *foti = new ObjTypeInfo(
            svfFnTy, Options::MaxFieldLimit(), ObjTypeInfo::FUNCTION_OBJ);
        pag->addFunObjNode(fobjId, foti, nullptr);
        FunObjVar *fobj = SVFUtil::cast<FunObjVar>(pag->getGNode(fobjId));
        fobj->initFunObjVar(
            fn.isOpaque(),
            fn.isOpaque(), // ??
            atfns.count(fn.id.name),
            !atfns.count(fn.id.name) && !dcfns.count(fn.id.name) && !isProgramEntryFunction(fn),
            mayReturn(fn),
            fn.sig.vararg,
            svfFnTy,
            new SVFLoopAndDomInfo,
            nullptr,
            new BasicBlockGraph,
            {},
            nullptr
        );
        // TODO: comment about realdeffun always being null, remove it later.

        fobjs.insert({fn.id.name, fobj});

        const Map<SVFIR::Index, SVFBasicBlock *> &svfbbs = generateBasicBlockGraph(fobj, fn);
        generateDomInfo(fobj, fn, svfbbs);
    }

    return fobjs;
}

/// Whether this function is main.
/// TODO: this is not generic enough.
bool Input::isProgramEntryFunction(const SVFIR::Function &fn)
{
    return fn.id.name == (SVF::Options::SVFMain() ? "svf.main" : "main");
}

}  // namespace SVF

