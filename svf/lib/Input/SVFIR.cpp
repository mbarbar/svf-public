#include <cassert>
#include <string>

#include "SVFIR/Ast.h"
#include "SVFIR/Err.h"
#include "SVFIR/Parser.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Variant.h"

#include "Graphs/ICFG.h"
#include "Graphs/PAG.h"
#include "Input/SVFIR.h"

namespace
{

}  // Anonymous namespace

namespace SVF
{

SVFIR::Result<SVFIR::TypedProgram> parseAndTypeSVFIRFile(const std::string &f)
{
    const SVFIR::Result<SVFIR::Program> &p = SVFIR::parseFile(f);
    if (SVFIR::is<SVFIR::Err>(p)) { return SVFIR::get<SVFIR::Err>(p); }

    const SVFIR::Result<SVFIR::TypedProgram> &tp =
        SVFIR::typeProgram(SVFIR::get<SVFIR::Program>(p));

    return tp;
}

void Input::buildGraphsFromSVFIR(const SVFIR::TypedProgram &tp)
{
    PAG *pag = PAG::getPAG();
    assert(pag->getNodeNumAfterPAGBuild() == 0 && "buildPAGFromSVFIR: PAG already built");

    TypeCache tc;
    const IdTable &idt = assignIds(tp);

    const Map<SVFIR::Name, FunObjVar *> &fobjs = generateFunObjVarsInPAG(pag, tp, tc, idt);
    pag->icfg = buildICFGFromSVFIR(tp, tc, fobjs);

    addUniqueNodesToPAG(pag, tc);
}

}  // namespace SVF
