#include "SVFIR/Ast.h"
#include "SVFIR/Index.h"
#include "SVFIR/Span.h"
#include "SVFIR/Statements.h"
#include "SVFIR/TypedProgram.h"

#include "Input/SVFIR.h"
#include "Input/Types.h"

namespace
{

}  // Anonymous namespace

namespace SVF
{

void Input::addUniqueNodesToPAG(PAG *pag, TypeCache &tc)
{
    const SVFType *i32ty = tc.getSVFType(SVFIR::IntType(SVFIR::IntType::Kind::I32, SVFIR::FAB_SPAN));

    ObjTypeInfo *blackhole = pag->createObjTypeInfo(i32ty);
    blackhole->setNumOfElements(0);
    pag->addBlackholeObjNode(blackhole);

    ObjTypeInfo *constant = pag->createObjTypeInfo(i32ty);
    constant->setNumOfElements(0);
    pag->addConstantObjNode(constant);

    pag->addBlackholePtrNode();

    const SVFType *ptrty = tc.getSVFType(SVFIR::PtrType(SVFIR::FAB_SPAN));
    pag->addConstantNullPtrValNode(pag->getNullPtr(), nullptr, ptrty);

    pag->addBlackHoleAddrStmt(pag->getBlkPtr());
}

// TODO: implement, move
void Input::addLocalVariablesToPAG(
    const SVFIR::TypedProgram &tp,
    PAG *pag,
    TypeCache &tc,
    const Map<SVFIR::Name, FunObjVar *> &fobjs,
    const std::vector<std::vector<std::vector<ICFGNode *>>> &icfgNodes
)
{
    NodeIDAllocator *nia = NodeIDAllocator::get();

    for (SVFIR::Index fi = 0; fi < tp.program.functions.size(); ++fi)
    {
        const SVFIR::Function &fn = tp.program.functions[fi];
        FunObjVar *fobj = fobjs.at(fn.id.name);
        // Opaque functions have no entry/exit node, so nullptr.
        const ICFGNode *entryNode = fn.isOpaque() ? nullptr : fobj->getEntryBlock()->front();
        const ICFGNode *exitNode = fn.isOpaque() ? nullptr : fobj->getExitBB()->back();

        pag->addFunValNode(nia->allocateValueId(), nullptr, fobj, tc.getSVFFunctionType(SVFIR::FnSig(fn)));

        const NodeID retId = nia->allocateValueId();
        pag->addRetNode(retId, fobj, tc.getSVFType(SVFIR::PtrType(SVFIR::FAB_SPAN)), exitNode);
        pag->returnFunObjSymMap[fobj] = retId;

        if (fn.vararg)
        {
            const NodeID vaId = nia->allocateValueId();
            pag->addVarargNode(vaId, fobj, tc.getSVFType(SVFIR::PtrType(SVFIR::FAB_SPAN)), entryNode);
            pag->varargFunObjSymMap[fobj] = vaId;
        }

        for (SVFIR::Index pi = 0; pi < fn.params.size(); ++pi)
        {
            const SVFIR::Param &param = fn.params[pi];
            const NodeID argId = nia->allocateValueId();
            // Formal params are defined at FunEntryICFGNode (where CallPE copies actual args).
            pag->addArgValNode(argId, pi, entryNode, fobj, tc.getSVFType(param.type));
            // TODO: setName?
            fobj->addArgument(SVFUtil::cast<ArgValVar>(pag->getGNode(argId)));
        }

        if (!fn.isOpaque())
        {
            for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
            {
                const SVFIR::BasicBlock &bb = fn.body.value()[bbi];
                for (SVFIR::Index si = 0; si < bb.stmts.size(); ++si)
                {
                    const SVFIR::Statement &stmt = bb.stmts[si];
                    ICFGNode *icfgNode = icfgNodes[fi][bbi][si];
                    addObjAndValNodes(pag, stmt, icfgNode, tp.symbols.fnTables.at(fn.id.name), tc);
                }
            }
        }
    }
}

void Input::addObjAndValNodes(
    PAG *pag,
    const SVFIR::Statement &stmt,
    const ICFGNode *icfgNode,
    const SVFIR::SymbolTable::TypeMap &varTypes,
    TypeCache &tc
)
{
    NodeIDAllocator *nia = NodeIDAllocator::get();
    ObjTypeInfo *oti = nullptr;  // TODO!!!

    if (SVFIR::is<SVFIR::AllocStmt>(stmt))
    {
        const SVFIR::AllocStmt &alloc = SVFIR::get<SVFIR::AllocStmt>(stmt);
        if (alloc.kind == SVFIR::AllocStmt::Kind::STACK)
        {
            pag->addStackObjNode(nia->allocateObjectId(), oti, icfgNode);
        }
        else
        {
            assert(alloc.kind == SVFIR::AllocStmt::Kind::HEAP);
            pag->addHeapObjNode(nia->allocateObjectId(), oti, icfgNode);
        }
    }

    std::optional<SVFIR::Id> defVar = SVFIR::introducedVar(stmt);
    const SVFIR::Type &ty = defVar.has_value()
        ? varTypes.at(defVar.value().name)
        : SVFIR::VoidType(SVFIR::FAB_SPAN);
    pag->addValNode(nia->allocateValueId(), tc.getSVFType(ty), icfgNode);

    for (const SVFIR::Val &val : SVFIR::operands(stmt))
    {
        // We don't need to do Ids because they have been handled at definition.
        if (SVFIR::is<SVFIR::TypedConstant>(val))
        {
            const SVFIR::TypedConstant &tconst = SVFIR::get<SVFIR::TypedConstant>(val);
            if (SVFIR::is<SVFIR::IntType>(tconst.type))
            {
                std::pair<s64_t, u64_t> ival = {0, 0};  // TODO!!!
                pag->addConstantIntObjNode(nia->allocateObjectId(), oti, ival, icfgNode);
                pag->addConstantIntValNode(nia->allocateValueId(), ival, icfgNode, tc.getSVFType(tconst.type));
            }
            else if (SVFIR::is<SVFIR::FloatType>(tconst.type))
            {
                double fpval = 0.0;  // TODO!!!
                pag->addConstantFPObjNode(nia->allocateObjectId(), oti, fpval, icfgNode);
                pag->addConstantFPValNode(nia->allocateValueId(), fpval, icfgNode, tc.getSVFType(tconst.type));
            }
            else if (SVFIR::is<SVFIR::PtrType>(tconst.type))
            {
                assert(SVFIR::is<SVFIR::NullConstant>(tconst.constant));
                pag->addConstantNullPtrObjNode(nia->allocateObjectId(), oti, icfgNode);
                // TODO: in OG, is this impossible?
                pag->addConstantNullPtrValNode(nia->allocateValueId(), icfgNode, tc.getSVFType(tconst.type));
            }
            else if (SVFIR::is<SVFIR::AggType>(tconst.type))
            {
                pag->addConstantDataObjNode(nia->allocateObjectId(), oti, icfgNode);
                pag->addConstantDataValNode(nia->allocateValueId(), icfgNode, tc.getSVFType(tconst.type));

            }
            else
            {
                assert(SVFIR::is<SVFIR::VoidType>(tconst.type));
                assert(false);
            }
        }
    }
}

}  // namespace SVF
