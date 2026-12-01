#include <string>

#include "SVFIR/Parser.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Err.h"

namespace SVF
{

/// Read filename, parse contents, type result.
SVFIR::Result<SVFIR::TypedProgram> parseAndTypeSVFIRFile(const std::string &);

void buildGraphsFromSVFIR(const SVFIR::TypedProgram &);

ICFG *buildICFGFromSVFIR(const SVFIR::TypedProgram &);

}  // namespace SVF
