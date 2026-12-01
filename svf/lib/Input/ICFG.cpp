#include "SVFIR/Ast.h"
#include "SVFIR/TypedProgram.h"

#include "Graphs/ICFG.h"
#include "Input/SVFIR.h"

namespace SVF
{

ICFG *buildICFGFromSVFIR(const TypedProgram &tp)
{
    ICFG *icfg = new ICFG();

    // The unique global ICFGNode at the entry of a program (before main).
    icfg->globalBlockNode = new GlobalICFGNode(icfg->totalICFGNode++);
    icfg->addGlobalICFGNode(icfg->globalBlockNode);

    // Add function entry and exit nodes.
}

}  // namespace SVF
