#include "SVFIR/Ast.h"
#include "SVFIR/Index.h"
#include "SVFIR/Span.h"
#include "SVFIR/Statements.h"

#include "Input/SVFIR.h"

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
    for (SVFIR::Index fi = 0; fi < tp.program.functions.size(); ++fi)
    {
        const SVFIR::Function &fn = tp.program.functions[fi];
        FunObjVar *fobj = fobjs.at(fn.id.name);
        pag->addFunValNode(1357, nullptr, fobj, tc.getSVFFunctionType(SVFIR::FnSig(fn)));

        for (SVFIR::Index pi = 0; pi < fn.params.size(); ++pi)
        {
            const SVFIR::Param &param = fn.params[pi];
            // Formal params are defined at FunEntryICFGNode (where CallPE copies actual args).
            // Opaque functions have no entry node, so nullptr.
            const ICFGNode *entryNode = fn.isOpaque() ? nullptr : fobj->getEntryBlock()->front();
            pag->addArgValNode(
                1357,
                pi,
                entryNode,
                fobj,
                tc.getSVFType(param.type)
            );
            // TODO: setName?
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
                    ObjTypeInfo *oti = nullptr;  // TODO!!!
                    //NodeID id = 1357;  // TODO!!!

                    if (SVFIR::is<SVFIR::AllocStmt>(stmt))
                    {
                        const SVFIR::AllocStmt &alloc = SVFIR::get<SVFIR::AllocStmt>(stmt);
                        if (alloc.kind == SVFIR::AllocStmt::Kind::STACK)
                        {
                            pag->addStackObjNode(1357, oti, icfgNode);
                        }
                        else
                        {
                            assert(alloc.kind == SVFIR::AllocStmt::Kind::HEAP);
                            pag->addHeapObjNode(1357, oti, icfgNode);
                        }
                    }

                    std::optional<SVFIR::Id> defVar = SVFIR::introducedVar(stmt);
                    if (defVar.has_value())
                    {
                        const SVFIR::Type &ty = tp.symbols.fnTables.at(fn.id.name).at(defVar.value().name);
                        pag->addValNode(1357, tc.getSVFType(ty), icfgNode);
                    }
                    else
                    {
                        pag->addValNode(1357, tc.getSVFType(SVFIR::VoidType(SVFIR::FAB_SPAN)), icfgNode);
                    }

                    for (const SVFIR::Val &val : SVFIR::operands(stmt))
                    {
                        // We don't need to do Ids because they have been handled at definition.
                        if (SVFIR::is<SVFIR::TypedConstant>(val))
                        {
                            const SVFIR::TypedConstant &tconst = SVFIR::get<SVFIR::TypedConstant>(val);
                            if (SVFIR::is<SVFIR::IntType>(tconst.type))
                            {
                                std::pair<s64_t, u64_t> ival = {0, 0};  // TODO!!!
                                pag->addConstantIntObjNode(1357, oti, ival, icfgNode);
                                pag->addConstantIntValNode(1357, ival, icfgNode, tc.getSVFType(tconst.type));
                            }
                            else if (SVFIR::is<SVFIR::FloatType>(tconst.type))
                            {
                                double fpval = 0.0;  // TODO!!!
                                pag->addConstantFPObjNode(1357, oti, fpval, icfgNode);
                                pag->addConstantFPValNode(1357, fpval, icfgNode, tc.getSVFType(tconst.type));
                            }
                            else if (SVFIR::is<SVFIR::PtrType>(tconst.type))
                            {
                                assert(SVFIR::is<SVFIR::NullConstant>(tconst.constant));
                                pag->addConstantNullPtrObjNode(1357, oti, icfgNode);
                                // TODO: in OG, is this impossible?
                                pag->addConstantNullPtrValNode(1357, icfgNode, tc.getSVFType(tconst.type));
                            }
                            else if (SVFIR::is<SVFIR::AggType>(tconst.type))
                            {
                                pag->addConstantDataObjNode(1357, oti, icfgNode);
                                pag->addConstantDataValNode(1357, icfgNode, tc.getSVFType(tconst.type));

                            }
                            else
                            {
                                assert(SVFIR::is<SVFIR::VoidType>(tconst.type));
                                assert(false);
                            }
                        }
                    }
                }
            }
        }
    }
}

}  // namespace SVF
