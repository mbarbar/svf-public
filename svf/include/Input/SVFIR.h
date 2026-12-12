#include <string>

#include "SVFIR/Parser.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Err.h"

#include "Graphs/ICFG.h"
#include "Graphs/PAG.h"
#include "Input/Identifiers.h"
#include "Input/Types.h"

namespace SVF
{

/// Read filename, parse contents, type result.
SVFIR::Result<SVFIR::TypedProgram> parseAndTypeSVFIRFile(const std::string &);

struct Input {
    static void buildGraphsFromSVFIR(const SVFIR::TypedProgram &);

    static ICFG *buildICFGFromSVFIR(const SVFIR::TypedProgram &);

    static void generateFunObjVarsInPAG(
        PAG *,
        const SVFIR::TypedProgram &,
        TypeCache &,
        const IdTable &
    );
};

}  // namespace SVF
