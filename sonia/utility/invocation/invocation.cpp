//  Sonia.one framework (c) by Alexander A Pototskiy
//  Sonia.one is licensed under the terms of the Open Source GPL 3.0 license.
//  For a license to use the Sonia.one software under conditions other than those described here, please contact me at admin@sonia.one

#include "sonia/config.hpp"
#include "invocation.hpp"
#include "sonia/singleton.hpp"
#include "sonia/logger/logger.hpp"

#include <atomic>
#include <cstddef>
#include <new>

namespace {

// Stands in front of the payload of every block that blob_result_allocate makes (the only place that sets
// blob_result::need_unpin). Its size is a multiple of the largest fundamental alignment, so the payload has the
// alignment that `new uint8_t[]` gives.
struct alignas(std::max_align_t) blob_header
{
    static constexpr uint32_t alive = 0xb10bc0de, released = 0xdeadb10b;

    std::atomic<uint32_t> magic{ alive }; // catches an address that isn't a block's, or a block that is released already
    std::atomic<uint32_t> refs{ 1 };

    uint8_t* payload() noexcept { return reinterpret_cast<uint8_t*>(this + 1); }

    // nullptr (and a record in the log) if the blob doesn't refer to a living block
    static blob_header* of(blob_result const& b, char const* operation) noexcept
    {
        // const_cast: the payload of a block is always mutable
        auto* h = static_cast<blob_header*>(const_cast<void*>(b.data.bp.payload_ptr)) - 1;
        if (h->magic.load(std::memory_order_relaxed) == alive) [[likely]] return h;
        report_unknown(b, operation);
        return nullptr;
    }

    static BOOST_NOINLINE void report_unknown(blob_result const& b, char const* operation) noexcept
    {
        try {
            GLOBAL_LOG_ERROR() << "a blob was not found for " << operation << " at: 0x" << std::hex << reinterpret_cast<uintptr_t>(b.data.bp.payload_ptr);
        } catch (...) {}
    }
};

// The number of the living blocks: changed when a block is made or freed, not by the copies of a value.
std::atomic<int64_t> living_blocks{ 0 };

// Reports the blocks that nobody has released when the services are closed, in every build: there can be no other leak
// detector on the machine.
class blob_leak_reporter : public sonia::singleton
{
    static inline std::atomic<bool> registered_{ false };

public:
    blob_leak_reporter() { registered_.store(true, std::memory_order_relaxed); }

    ~blob_leak_reporter() override
    {
        registered_.store(false, std::memory_order_relaxed); // the services can be started again
        if (int64_t count = living_blocks.load(std::memory_order_relaxed); count > 0) {
            GLOBAL_LOG_ERROR() << "BLOB LEAKS: " << count;
        }
    }

    // called for every new block; the services are asked only once
    static void ensure()
    {
        if (!registered_.load(std::memory_order_relaxed)) [[unlikely]] {
            sonia::as_singleton<blob_leak_reporter>();
        }
    }
};

blob_header* new_block(size_t size)
{
    blob_leak_reporter::ensure();
    auto* h = new (::operator new(sizeof(blob_header) + size)) blob_header;
    living_blocks.fetch_add(1, std::memory_order_relaxed);
    return h;
}

void delete_block(blob_header* h) noexcept
{
    h->magic.store(blob_header::released, std::memory_order_relaxed);
    ::operator delete(h);
    living_blocks.fetch_sub(1, std::memory_order_relaxed);
}

} // anonymous namespace

// allocates only top level array!!!
void blob_result_allocate(blob_result * b, bool no_inplace)
{
    // A raw-scalar reference (see raw_reference_blob_result) must always stay a live alias into
    // its target's actual storage -- snapshotting it into owned memory here would silently turn it
    // into a frozen copy, the same class of bug BUGFIXES.md documents for reference_blob_result.
    if (is_raw_ref(*b)) return;
    if (b->need_unpin) return; // already allocated
    blob_result inplace_buffer;
    void const* ptr;
    uint32_t sz;
    if (b->inplace_size) {
        // already inplace; a small bigint or decimal has another layout there than out of line, so it has to stay
        if (!no_inplace || b->type == blob_type::bigint || b->type == blob_type::decimal) return;
        inplace_buffer = *b;
        ptr = inplace_buffer.data.ui8array;
        sz = b->inplace_size;
    } else {
        ptr = b->data.bp.payload_ptr;
        sz = b->data.bp.size;
        if (!sz) return; // nothing to allocate
    }
    
    static_assert(sizeof(b->data.ui8array) == 14);
    if (!no_inplace && sz <= sizeof(b->data.ui8array) - b->bp_reserved_used * 2) {
        b->inplace_size = static_cast<uint8_t>(sz);
        if (ptr) {
            std::memcpy(b->data.ui8array, ptr, sz);
        }
    } else {
        uint8_t* data = new_block(sz)->payload();
        if (ptr) {
            std::memcpy(data, ptr, sz);
        }
        b->data.bp.payload_ptr = data;
        b->data.bp.size = sz;
        b->inplace_size = 0;
        b->need_unpin = 1;
    }
    // elements should be pinned by callee
    /*
    if (b->type == blob_type::tuple) {
        blob_result* pblob = mutable_data_of<blob_result>(*b), *epblob = pblob + array_size_of<blob_result>(*b);
        for (; pblob != epblob; blob_result_pin(pblob++));
    }
    */
}

void blob_result_pin(blob_result * b)
{
    if (!b->need_unpin) return;
    if (blob_header* h = blob_header::of(*b, "pinning"); h) [[likely]] {
        h->refs.fetch_add(1, std::memory_order_relaxed); // the caller has a reference, so the block can't go away here
    }
}

void blob_result_unpin(blob_result * b)
{
    try {
        if (b->need_unpin) {
            blob_header* h = blob_header::of(*b, "unpinning");
            b->need_unpin = 0;
            // acq_rel: what the other threads did to the value comes before its destruction
            if (!h || h->refs.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
            struct block_guard
            {
                blob_header* h;
                ~block_guard() { delete_block(h); }
            } guard{ h };
            // the destructor of an object may release other blobs, no lock is held here
            if (b->type == blob_type::object) {
                reinterpret_cast<sonia::invocation::object*>(h->payload())->~object();
            } else if (b->type == blob_type::tuple || b->type == blob_type::blob_reference) {
                blob_result* pblob = mutable_data_of<blob_result>(*b), * epblob = pblob + array_size_of<blob_result>(*b);
                for (; pblob != epblob; blob_result_unpin(pblob++));
            }
        } else if (b->type == blob_type::object) {
            mutable_data_of<sonia::invocation::object>(*b)->~object();
        }
    } catch (...) {
        GLOBAL_LOG_ERROR() << "blob_result_unpin: unknown exception: " << boost::current_exception_diagnostic_information();
    }
}
