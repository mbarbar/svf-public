#include "SVFIR/Ast.h"
#include "SVFIR/Index.h"
#include "SVFIR/Span.h"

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

void Input::addNonFunctionObjsToPAGs(const SVFIR::TypedProgram &tp, PAG *pag, TypeCache &tc)
{
    for (SVFIR::Index fi = 0; fi < tp.program.functions.size(); ++fi)
    {
        const SVFIR::Function &fn = tp.program.functions[fi];
        if (!fn.isOpaque())
        {
            for (SVFIR::Index bbi = 0; bbi < fn.body.value().size(); ++bbi)
            {
                const SVFIR::BasicBlock &bb = fn.body.value()[bbi];
                for (SVFIR::Index si = 0; si < bb.stmts.size(); ++si)
                {
                    const SVFIR::Statement &stmt = bb.stmts[si];
                    if (SVFIR::is<SVFIR::AllocStmt>(stmt))
                    {
                        const SVFIR::AllocStmt &alloc = SVFIR::get<SVFIR::AllocStmt>(stmt);
                        if (alloc.kind == SVFIR::AllocStmt::Kind::HEAP)
                        {
                            //pag->addHeapObjNode(id, oti, icfgNode);
                        }
                        else
                        {
                            assert(alloc.kind == SVFIR::AllocStmt::Kind::STACK);
                            //pag->addStackObjNode(id, oti, icfgNode);
                        }
                    }
                    const ICFGNode *icfgNode = nullptr; // TODO!
                    (void)icfgNode;
                }
            }
        }
    }
}

void Input::addLocalVariablesToPAG(const SVFIR::TypedProgram &tp, PAG *, TypeCache &)
{
}

}  // namespace SVF
