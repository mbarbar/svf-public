#include <string>

#include "SVFIR/Parser.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Err.h"

#include "Graphs/ICFG.h"
#include "Graphs/PAG.h"
#include "Input/Types.h"

namespace SVF
{

/// Read filename, parse contents, type result.
SVFIR::Result<SVFIR::TypedProgram> parseAndTypeSVFIRFile(const std::string &);

struct Input {
    static void buildGraphsFromSVFIR(const SVFIR::TypedProgram &);

    static std::vector<std::vector<std::vector<ICFGNode *>>> buildICFGFromSVFIR(
        ICFG *,
        const SVFIR::TypedProgram &,
        TypeCache &,
        const Map<SVFIR::Name, FunObjVar *> &fobjs
    );

    static void addUniqueNodesToPAG(PAG *, TypeCache &);

    static Map<SVFIR::Name, FunObjVar *> generateFunObjVarsInPAG(
        PAG *,
        const SVFIR::TypedProgram &,
        TypeCache &
    );

    static void addNonFunctionObjsToPAGs(const SVFIR::TypedProgram &, PAG *, TypeCache &);

    static void addLocalVariablesToPAG(
        const SVFIR::TypedProgram &,
        PAG *,
        TypeCache &,
        const Map<SVFIR::Name, FunObjVar *> &,
        const std::vector<std::vector<std::vector<ICFGNode *>>> &
    );

    // Helper to ^.
    static void addObjAndValNodes(
        PAG *,
        const SVFIR::Statement &,
        const ICFGNode *,
        const SVFIR::SymbolTable::TypeMap &,
        TypeCache &
    );

    // Helper to ^.
    // Returns val.
    static NodeID addConstantObjAndValNodes(
        PAG *,
        const SVFIR::TypedConstant &,
        const ICFGNode *,
        TypeCache &tc
    );

    // TODO: move this elsewhere.
    static bool isProgramEntryFunction(const SVFIR::Function &fn);
};

}  // namespace SVF
