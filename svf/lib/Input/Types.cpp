#include "SVFIR/Ast.h"
#include "SVFIR/Pretty.h"
#include "SVFIR/TypedProgram.h"

#include "Input/Types.h"
#include "SVFValues/SVFType.h"
#include "Util/GeneralType.h"
#include "Util/NodeIDAllocator.h"

namespace SVF
{

SVFType *TypeCache::getSVFType(const SVFIR::Type &irty)
{
    SVFType *svfty = nullptr;

    const auto it = types.find(irty);
    if (it != types.cend()) { svfty = it->second; }
    else
    {
        const NodeID tid = NodeIDAllocator::get()->allocateTypeId();
        if (SVFIR::is<SVFIR::VoidType>(irty))
        {
            // TODO: this should never happen.
            // TODO: is it a single value? I guess it is a singleton...
            SVFOtherType *oty = new SVFOtherType(tid, true, 0);
            oty->setRepr("void");
            svfty = oty;
        }
        else if (SVFIR::is<SVFIR::IntType>(irty))
        {
            const SVFIR::IntType &it = SVFIR::get<SVFIR::IntType>(irty);
            svfty = new SVFIntegerType(tid, it.width() / 8);
        }
        else if (SVFIR::is<SVFIR::FloatType>(irty))
        {
            const SVFIR::FloatType &ft = SVFIR::get<SVFIR::FloatType>(irty);
            SVFOtherType *oty = new SVFOtherType(tid, true, ft.width() / 8);
            oty->setRepr(SVFIR::pretty(ft));
            svfty = oty;
        }
        else if (SVFIR::is<SVFIR::PtrType>(irty))
        {
            // TODO: byte size??
            svfty = new SVFPointerType(tid, 0);
        }
        else
        {
            assert(SVFIR::is<SVFIR::AggType>(irty));
            const SVFIR::AggType &at = SVFIR::get<SVFIR::AggType>(irty);
            // Fields are never used except in svf-llvm so nullptr is okay.
            // Once svf-llvm is gone, this'll be gone too.
            std::vector<const SVFType *> fields(at.slots, nullptr);
            // TODO: byte size
            svfty = new SVFStructType(tid, fields, at.slots);
        }

        types.insert({irty, svfty});
    }

    return svfty;
}

SVFFunctionType *TypeCache::getSVFFunctionType(const SVFIR::Signature &sig)
{
    SVFFunctionType *svfty = nullptr;
    const auto it = sigs.find(sig);
    if (it != sigs.cend()) { svfty = it->second; }
    else
    {
        const NodeID tid = NodeIDAllocator::get()->allocateTypeId();
        const SVFType *ret = getSVFType(sig.ret);
        std::vector<const SVFType *> params;
        for (const SVFIR::Type &p : sig.params) { params.push_back(getSVFType(p)); }
        svfty = new SVFFunctionType(tid, ret, params, sig.vararg);
    }

    return svfty;
}

}  // namespace SVF
