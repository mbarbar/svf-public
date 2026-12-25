#ifndef TYPES_H
#define TYPES_H

#include "SVFIR/Ast.h"
#include "SVFIR/TypedProgram.h"

#include "SVFValues/SVFType.h"

namespace SVF
{

/// Maps SVFIR types and signatures to a unique SVFType.
/// Getters will retrieve the SVFType from a map if it exists, otherwise
/// first creating and storing it in a map.
class TypeCache
{
    Map<SVFIR::Type, SVFType *> types;
    Map<SVFIR::Signature, SVFFunctionType *> sigs;

public:
    TypeCache(void) { }

    SVFType *getSVFType(const SVFIR::Type &);
    SVFFunctionType *getSVFFunctionType(const SVFIR::Signature &);
};

}

template <>
struct std::hash<SVFIR::Type>
{
    size_t operator()(const SVFIR::Type &t) const
    {
        SVF::Hash<std::pair<std::string, size_t>> h;
        if (SVFIR::is<SVFIR::VoidType>(t)) { return h({"void", 0}); }
        else if (SVFIR::is<SVFIR::PtrType>(t)) { return h({"ptr", 0}); }
        else if (SVFIR::is<SVFIR::IntType>(t))
        {
            const SVFIR::IntType &it = SVFIR::get<SVFIR::IntType>(t);
            return h({"int", it.width()});
        }
        else if (SVFIR::is<SVFIR::FloatType>(t))
        {
            const SVFIR::FloatType &ft = SVFIR::get<SVFIR::FloatType>(t);
            return h({"float", ft.width()});
        }
        else
        {
            assert(SVFIR::is<SVFIR::AggType>(t));
            const SVFIR::AggType &at = SVFIR::get<SVFIR::AggType>(t);
            return h({"agg", at.slots});
        }
    }
};

template <>
struct std::hash<SVFIR::Signature>
{
    size_t operator()(const SVFIR::Signature &sig) const
    {
        SVF::Hash<std::pair<std::pair<SVFIR::Type, std::vector<SVFIR::Type>>, bool>> h;
        return h({{sig.ret, sig.params}, sig.vararg});
    }
};

#endif // TYPES_H
