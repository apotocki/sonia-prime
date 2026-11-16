//  Sonia.one framework (c) by Alexander A Pototskiy
//  Sonia.one is licensed under the terms of the Open Source GPL 3.0 license.
//  For a license to use the Sonia.one software under conditions other than those described here, please contact me at admin@sonia.one

#include "sonia/config.hpp"
#include "jni_decoder.hpp"
#include "sonia/java/jni_env.hpp"
#include "sonia/java/jni_ref.hpp"
//#include "jni_encoder.hpp"
#include "jni_invoker.hpp"
#include "jni_proxy.hpp"
#include "jni_native_handle.hpp"

namespace sonia::invocation {

jni_object_ref::jni_object_ref(jni_invoker& inv, JNIEnv* penv, jobject obj, bool weak)
    : invoker_{ &inv }
    , ref_{ inv.new_ref(penv, obj, weak) }
    , weak_{ weak }
{}

jni_object_ref::~jni_object_ref()
{
    invoker_->delete_ref(ref_, weak_);
}

smart_blob jni_callable_proxy::invoke(span<const blob_result> args)
{
    return obj_.invoker().call_invoke(obj_.get(), args);
}

shared_ptr<invocable> jni_invocable_proxy::self_as_invocable_shared()
{
    return shared_from_this();
}

bool jni_invocable_proxy::has_method(string_view methodname) const
{
    try {
        return obj_.invoker().has_method(obj_.get(), methodname);
    } catch (...) {
        return false;
    }
}

bool jni_invocable_proxy::try_invoke(string_view methodname, span<const blob_result> args, smart_blob& result) noexcept
{
    try {
        result = obj_.invoker().invoke(obj_.get(), methodname, args);
        return true;
    } catch (...) {
        return false;
    }
}

bool jni_invocable_proxy::try_set_property(string_view propname, blob_result const& val)
{
    // GLOBAL_LOG_INFO() << "setting property '" << propname << "' with value: " << val;
    try {
        obj_.invoker().set_property(obj_.get(), propname, val);
        return true;
    }
    catch (...) {
        GLOBAL_LOG_ERROR() << "failed to set property '" << propname << "', error: " << boost::current_exception_diagnostic_information();
        return false;
    }
}

bool jni_invocable_proxy::try_get_property(string_view propname, smart_blob& result) const
{
    try {
        result = obj_.invoker().get_property(obj_.get(), propname);
        //GLOBAL_LOG_INFO() << "got property '" << propname << "' with value: " << result;
        return true;
    } catch (...) {
        GLOBAL_LOG_ERROR() << "failed to get property '" << propname << "', error: " << boost::current_exception_diagnostic_information();
        return false;
    }
}

blob_result jni_decoder::decode(JNIEnv* penv, jobject obj)
{
    return as_singleton<jni_decoder>(penv)->do_decode(penv, obj);
}

blob_result jni_decoder::do_decode(JNIEnv* penv, jobject obj) const
{
    if (!obj) return nil_blob_result();
    
    jni_env env{ penv };
    auto objcls = env.get_class(obj);
    auto jclsname = env.get_class_name(*objcls);
    auto chars = env.get_string_utf_chars(*jclsname);

    if (auto it = type_handlers_.find(string_view{ chars.c_str() }); it != type_handlers_.end()) {
        return it->second(this, penv, obj);
    }
    for (auto const& ph : polymorphic_type_handlers_) {
        if (env->IsInstanceOf(obj, ph.first)) {
            return ph.second(this, penv, obj);
        }
    }
    throw exception("jni_decoder::decode: unknown type: %1%"_fmt % chars.c_str());
}

jni_decoder::jni_decoder(JNIEnv* penv)
{
    jni_env env{ penv };
    
    jni_invoker& inv = *as_singleton<jni_invoker>(penv);

    {
        auto boolean_cls = env.get_class(jni_traits<jboolean>::class_name);
        boolean_booleanValue_ = env.get_jmethod(*boolean_cls, "booleanValue", "()Z");
    }
    {
        auto byte_cls = env.get_class(jni_traits<jbyte>::class_name);
        byte_byteValue_ = env.get_jmethod(*byte_cls, "byteValue", "()B");
    }
    {
        auto short_cls = env.get_class(jni_traits<jshort>::class_name);
        short_shortValue_ = env.get_jmethod(*short_cls, "shortValue", "()S");
    }
    {
        auto int_cls = env.get_class(jni_traits<jint>::class_name);
        int_intValue_ = env.get_jmethod(*int_cls, "intValue", "()I");
    }
    {
        auto long_cls = env.get_class(jni_traits<jlong>::class_name);
        long_longValue_ = env.get_jmethod(*long_cls, "longValue", "()J");
    }
    {
        auto float_cls = env.get_class(jni_traits<jfloat>::class_name);
        float_floatValue_ = env.get_jmethod(*float_cls, "floatValue", "()F");
    }
    {
        auto double_cls = env.get_class(jni_traits<jdouble>::class_name);
        double_doubleValue_ = env.get_jmethod(*double_cls, "doubleValue", "()D");
    }
    {
        auto bigint_cls = env.get_class("java/math/BigInteger");
        bigint_signum_ = env.get_jmethod(*bigint_cls, "signum", "()I");
        bigint_abs_ = env.get_jmethod(*bigint_cls, "abs", "()Ljava/math/BigInteger;");
        bigint_toByteArray_ = env.get_jmethod(*bigint_cls, "toByteArray", "()[B");
    }
    weak_invocable_target_fld_ = env.get_jfield(*inv.weak_invocable_cls, "target", "Lcom/sonia/invocation/Invocable;");

    type_handlers_["java.lang.String"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        auto chars = env.get_string_utf_chars((jstring)obj);
        blob_result result = string_blob_result(chars.c_str());
        blob_result_allocate(&result);
        return result;
    };
    type_handlers_["java.lang.Boolean"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jboolean value = env.invoke<jboolean>(nullptr, obj, p->boolean_booleanValue_);
        return bool_blob_result(value);
    };
    type_handlers_["java.lang.Byte"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jbyte value = env.invoke<jbyte>(nullptr, obj, p->byte_byteValue_);
        return i8_blob_result(value);
    };
    type_handlers_["java.lang.Short"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jshort value = env.invoke<jshort>(nullptr, obj, p->short_shortValue_);
        return i16_blob_result(value);
    };
    type_handlers_["java.lang.Integer"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jint value = env.invoke<jint>(nullptr, obj, p->int_intValue_);
        return i32_blob_result(value);
    };
    type_handlers_["java.lang.Long"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jlong value = env.invoke<jlong>(nullptr, obj, p->long_longValue_);
        return i64_blob_result(value);
    };
    type_handlers_["java.lang.Float"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jfloat value = env.invoke<jfloat>(nullptr, obj, p->float_floatValue_);
        return f32_blob_result(value);
    };
    type_handlers_["java.lang.Double"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jdouble value = env.invoke<jdouble>(nullptr, obj, p->double_doubleValue_);
        return f64_blob_result(value);
    };
    // the script's `integer`
    type_handlers_["java.math.BigInteger"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        using limb_t = invocation_bigint_limb_type;
        jint sign = penv->CallIntMethod(obj, p->bigint_signum_);
        jobject absval = penv->CallObjectMethod(obj, p->bigint_abs_);
        auto bytes = static_cast<jbyteArray>(penv->CallObjectMethod(absval, p->bigint_toByteArray_));
        jsize n = penv->GetArrayLength(bytes);
        std::vector<jbyte> magnitude(n); // big-endian
        penv->GetByteArrayRegion(bytes, 0, n, magnitude.data());
        penv->DeleteLocalRef(bytes);
        penv->DeleteLocalRef(absval);
        std::vector<limb_t> limbs((n + sizeof(limb_t) - 1) / sizeof(limb_t), 0); // little-endian limbs
        for (jsize i = 0; i < n; ++i) {
            size_t pos = static_cast<size_t>(n - 1 - i); // from the least significant byte
            limbs[pos / sizeof(limb_t)] |= static_cast<limb_t>(static_cast<uint8_t>(magnitude[i])) << (8 * (pos % sizeof(limb_t)));
        }
        while (!limbs.empty() && !limbs.back()) limbs.pop_back();
        blob_result result = bigint_blob_result(numetron::basic_integer_view<limb_t>{ std::span<const limb_t>{ limbs }, sign < 0 ? -1 : 1 });
        blob_result_allocate(&result); // the limbs are local
        return result;
    };

    // an object array (e.g. a String[]/Object[] property value) becomes a tuple of its decoded elements
    auto decode_object_array = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jni_env env{ penv };
        jobjectArray arr = static_cast<jobjectArray>(obj);
        jsize length = env.get_array_length(arr);
        std::vector<smart_blob> items; // owns the decoded elements until the tuple takes them
        items.reserve(length);
        for (jsize index = 0; index < length; ++index) {
            auto el = env.get_object_array_element(arr, index);
            items.emplace_back(p->do_decode(penv, *el));
        }
        std::vector<blob_result> elems;
        elems.reserve(items.size());
        for (auto& item : items) elems.push_back(item.detach());
        blob_result result = make_blob_result(blob_type::tuple, elems.data(), static_cast<uint32_t>(elems.size() * sizeof(blob_result)));
        blob_result_allocate(&result);
        return result;
    };
    type_handlers_["[Ljava.lang.Object;"] = decode_object_array;
    type_handlers_["[Ljava.lang.String;"] = decode_object_array;

    // a long[] (e.g. a table row path) becomes an i64 array
    type_handlers_["[J"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        auto arr = static_cast<jlongArray>(obj);
        jsize n = penv->GetArrayLength(arr);
        std::vector<int64_t> values(n);
        if (n) penv->GetLongArrayRegion(arr, 0, n, reinterpret_cast<jlong*>(values.data()));
        return array_blob_result(std::span<int64_t>{ values }, true); // owns a copy
    };

    // a byte[] (e.g. a key / IV of the algorithms' form) becomes a ui8 array
    type_handlers_["[B"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        auto arr = static_cast<jbyteArray>(obj);
        jsize n = penv->GetArrayLength(arr);
        std::vector<uint8_t> values(n);
        if (n) penv->GetByteArrayRegion(arr, 0, n, reinterpret_cast<jbyte*>(values.data()));
        return array_blob_result(std::span<uint8_t>{ values }, true); // owns a copy
    };

    // an Invocable that native should reference weakly, see com.sonia.invocation.WeakInvocable
    type_handlers_["com.sonia.invocation.WeakInvocable"] = [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
        if (!obj) return nil_blob_result();
        jobject target = penv->GetObjectField(obj, p->weak_invocable_target_fld_);
        if (!target) return nil_blob_result();
        using wrapper_object_t = wrapper_object<shared_ptr<invocable>>;
        blob_result result = object_blob_result<wrapper_object_t>(make_shared<jni_invocable_proxy>(*as_singleton<jni_invoker>(penv), penv, target, true));
        penv->DeleteLocalRef(target);
        return result;
    };

    get_native_handle_ = env.get_jmethod(*inv.native_invocable_cls, "getHandle", "()J"); // declared in NativeObject

    // must precede the generic Invocable/Callable handlers below: NativeInvocable/NativeCallable implement
    // those interfaces too, but wrap a native object that is handed back as is instead of being proxied again
    polymorphic_type_handlers_.emplace_back(
        *inv.native_invocable_cls,
        [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
            jni_env env{ penv };
            jlong handle = env.invoke<jlong>(nullptr, obj, p->get_native_handle_);
            using wrapper_object_t = wrapper_object<shared_ptr<invocable>>;
            return object_blob_result<wrapper_object_t>(native_handle_ref<invocable>(handle));
        });

    polymorphic_type_handlers_.emplace_back(
        *inv.native_callable_cls,
        [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
            jni_env env{ penv };
            jlong handle = env.invoke<jlong>(nullptr, obj, p->get_native_handle_);
            using wrapper_object_t = wrapper_object<shared_ptr<callable>>;
            return object_blob_result<wrapper_object_t>(native_handle_ref<callable>(handle));
        });

    polymorphic_type_handlers_.emplace_back(
        *inv.invocable_cls,
        [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
            if (!obj) return nil_blob_result();
            using wrapper_object_t = wrapper_object<shared_ptr<invocable>>;
            return object_blob_result<wrapper_object_t>(make_shared<jni_invocable_proxy>(*as_singleton<jni_invoker>(penv), penv, obj, false));
        });

    polymorphic_type_handlers_.emplace_back(
        *inv.callable_cls,
        [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
            if (!obj) return nil_blob_result();
            using wrapper_object_t = wrapper_object<shared_ptr<callable>>;
            return object_blob_result<wrapper_object_t>(make_shared<jni_callable_proxy>(*as_singleton<jni_invoker>(penv), penv, obj));
        });

    // a Java exception passed as a value (e.g. CallbackBean reporting a failed call) becomes an error blob
    throwable_toString_ = env.get_jmethod(*inv.throwable_cls, "toString", "()Ljava/lang/String;");
    polymorphic_type_handlers_.emplace_back(
        *inv.throwable_cls,
        [](jni_decoder const* p, JNIEnv* penv, jobject obj) -> blob_result {
            if (!obj) return nil_blob_result();
            jni_env env{ penv };
            auto text = env.invoke<jobject>(nullptr, obj, p->throwable_toString_);
            if (!*text) return error_blob_result("java exception"sv, true);
            auto chars = env.get_string_utf_chars((jstring)*text);
            return error_blob_result(string_view{ chars.c_str() }, true);
        });
}

}
