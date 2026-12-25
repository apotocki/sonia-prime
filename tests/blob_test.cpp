//  Sonia.one framework (c) by Alexander A Pototskiy
//  Sonia.one is licensed under the terms of the Open Source GPL 3.0 license.
//  For a license to use the Sonia.one software under conditions other than those described here, please contact me at admin@sonia.one

#include "sonia/config.hpp"

#include <atomic>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

#include "sonia/utility/invocation/invocation.hpp"

#include "applied/sonia_test.hpp"

using namespace sonia;

namespace {

// counts its living instances; an instance can own another blob
struct counted : invocation::object
{
    static inline std::atomic<int> alive = 0, destroyed = 0;
    smart_blob next;

    explicit counted(smart_blob n = {}) : next{ std::move(n) } { ++alive; }
    ~counted() override { --alive; ++destroyed; }
};

smart_blob new_counted(smart_blob next = {}) { return smart_blob{ object_blob_result<counted>(std::move(next)) }; }

struct throwing : invocation::object
{
    throwing() { throw exception("throwing"); }
};

// checks that `n` objects have been destroyed since the construction, and that none is left
struct expect_destroyed
{
    int n, before = counted::destroyed;
    explicit expect_destroyed(int n_) : n{ n_ } {}
    ~expect_destroyed()
    {
        BOOST_CHECK_EQUAL(counted::destroyed - before, n);
        BOOST_CHECK_EQUAL(counted::alive.load(), 0);
    }
};

}

void blob_test()
{
    // an object: destroyed once, by the last of its owners
    {
        expect_destroyed e{ 1 };
        smart_blob a = new_counted();
        smart_blob b = a, c{ *a };
        a = smart_blob{};
        b = c;
        BOOST_CHECK_EQUAL(counted::alive.load(), 1);
        smart_blob d = std::move(c);
        b = smart_blob{};
        BOOST_CHECK_EQUAL(counted::alive.load(), 1);
    }

    // the constructor of an object throws: the block is released
    BOOST_CHECK_THROW(object_blob_result<throwing>(), exception);

    // an object whose destructor releases other blobs
    {
        expect_destroyed e{ 100 };
        smart_blob chain;
        for (int i = 0; i < 100; ++i) chain = new_counted(std::move(chain));
        smart_blob copy = chain;
    }

    // tuples of objects, nested
    {
        expect_destroyed e{ 3 };
        smart_blob shared = new_counted();
        smart_blob t{ tuple_blob_result(std::tuple{ smart_blob{ shared }.detach(), new_counted().detach() }) };
        smart_blob t2{ tuple_blob_result(std::tuple{ smart_blob{ t }.detach(), new_counted().detach(), 5 }) };
        smart_blob t3 = t2;
        t = smart_blob{};
        t2 = smart_blob{};
        BOOST_CHECK_EQUAL(counted::alive.load(), 3);
        t3 = smart_blob{};
        BOOST_CHECK_EQUAL(counted::alive.load(), 1); // `shared`
    }

    // references: to an object, to a reference
    {
        expect_destroyed e{ 1 };
        smart_blob r = new_counted();
        r.referify();
        smart_blob rr = r;
        rr.referify();
        smart_blob copy = rr;
        r.replace(smart_blob{});
        rr.replace(smart_blob{});
        BOOST_CHECK_EQUAL(counted::alive.load(), 1);
        BOOST_CHECK(unref(*copy).type == blob_type::object);
    }

    // strings around the size that fits into the blob itself, and larger ones
    for (size_t sz : { 0, 1, 13, 14, 15, 16, 17, 1000, 100000 }) {
        std::string text(sz, 'a');
        if (sz) text.back() = 'z';
        smart_blob a{ string_blob_result(string_view{ text }) };
        a.allocate();
        BOOST_CHECK_EQUAL((bool)a->need_unpin, sz > 14);
        smart_blob b = a;
        std::string const copy = text;
        text.assign(sz, '-'); // the blob has its own data
        a = smart_blob{};
        BOOST_CHECK(b.as<string_view>() == copy);
    }

    // out of the blob on request, whatever the bytes are
    {
        uint8_t const zeros[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 7, 8 };
        smart_blob a{ array_blob_result(zeros) };
        a.allocate();
        BOOST_CHECK(a.is_inplace());
        a.allocate(true);
        BOOST_CHECK(!a.is_inplace() && a->need_unpin);
        smart_blob b = a;
        a = smart_blob{};
        BOOST_REQUIRE_EQUAL(b.size(), sizeof(zeros));
        BOOST_CHECK(std::equal(zeros, zeros + sizeof(zeros), b.data_of<uint8_t>()));
    }

    // a number in the blob itself stays there: its layout out of the blob is another one
    {
        smart_blob a{ bigint_blob_result(numetron::integer{ 12345 }) };
        a.allocate(true);
        BOOST_CHECK(a.is_inplace());
        BOOST_CHECK(a.as<int>() == 12345);
    }

    // the payload is aligned as that of operator new
    for (uint32_t sz = 15; sz < 100; ++sz) {
        smart_blob a{ make_blob_result(arrayify(blob_type::ui8), nullptr, sz) };
        a.allocate();
        BOOST_CHECK_EQUAL(reinterpret_cast<uintptr_t>(a.get_pointer()) % alignof(std::max_align_t), 0);
    }
}

// copies of the same values made and released by several threads
void blob_threads_test()
{
    static constexpr int thread_count = 4, turns = 20000;
    expect_destroyed e{ 2 };
    smart_blob object = new_counted();
    smart_blob text{ string_blob_result("a string of more than fourteen bytes"sv) };
    text.allocate();
    smart_blob tuple{ tuple_blob_result(std::tuple{ new_counted().detach(), smart_blob{ text }.detach() }) };

    std::atomic<int> errors = 0;
    std::vector<std::thread> threads;
    for (int t = 0; t < thread_count; ++t) {
        // every thread has its own copies, the last ones are released in the threads
        threads.emplace_back([&errors, o = object, s = text, u = tuple]() mutable {
            for (int i = 0; i < turns; ++i) {
                smart_blob o1 = o, s1 = s, u1 = u;
                smart_blob o2 = std::move(o1);
                if (s1.as<string_view>().size() != 36) ++errors;
                if (u1.size_of<blob_result>() != 2) ++errors;
            }
            o = smart_blob{};
            s = smart_blob{};
            u = smart_blob{};
        });
    }
    object = smart_blob{};
    text = smart_blob{};
    tuple = smart_blob{};
    for (auto& t : threads) t.join();
    BOOST_CHECK_EQUAL(errors.load(), 0);
}

void blob_test_registrar()
{
    register_test(BOOST_TEST_CASE(&blob_test));
    register_test(BOOST_TEST_CASE(&blob_threads_test));
}

#ifdef AUTO_TEST_REGISTRATION
AUTOTEST(blob_test_registrar)
#endif
