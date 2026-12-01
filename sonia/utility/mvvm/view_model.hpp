//  Sonia.one framework(c) by Alexander A Pototskiy
//  Sonia.one is licensed under the terms of the Open Source GPL 3.0 license.
//  For a license to use the Sonia.one software under conditions other than those described here, please contact me at admin@sonia.one

#pragma once

#include <atomic>
#include <set>

#include "sonia/cstdint.hpp"
#include "sonia/string.hpp"
#include "sonia/span.hpp"
#include "sonia/shared_ptr.hpp"
#include "sonia/concurrency.hpp"
#include "sonia/variant.hpp"
#include "sonia/small_vector.hpp"
//#include "sonia/utility/automatic_polymorphic.hpp"
#include "sonia/utility/invocation/invocable_registry.hpp"
#include "sonia/utility/invocation/event_emitter.hpp"
#include "sonia/services/scheduler/scheduler.hpp"

namespace sonia {

/*
struct response_item
{
    uint16_t buttons;
    std::vector<small_string> args;

    bool has_button(button_type b) const { return !!(buttons & static_cast<uint16_t>(b)); }
};
*/

enum class status_type : int16_t {
    INVALIDATED_ST = 0,
    OBSOLETED_ST = 1,
    READY_ST = 2,
    DATA_CHANGED_ST = 3,
    PROPERTY_CHANGED_ST = 4,
    ASK_ST = 5,
    START_OP = 6,
    FINISH_OP = 7,
    //CLOSE_FORM_OP    = 5,

    CANCEL_ST = -1,
    CONTENT_ERROR_ST = -2,
    OP_ERROR_ST = -3
};

using cancel_flag_type = std::atomic<int>;

class view_model 
    : public virtual invocation::invocable
    , public invocation::registrar<view_model>
{
    friend class invocation::registrar<view_model>;

public:
    class manager
    {
    public:
        virtual ~manager() = default;
        virtual scheduler& get_scheduler() const = 0;

        //typedef void(*on_invoke_cv_result_setter)(void*, blob_result*, uint32_t); // cookie, results, result count
        //virtual void invoke_callback(void* cookie, int32_t vmid, string_view method_name, span<const blob_result>, on_invoke_cv_result_setter setter) = 0;

        //virtual smart_blob invoke_callback(blob_result const& cbid, string_view method_name, span<const blob_result>) = 0;

        //virtual int on_state_change_callback(int32_t vmid, status_type, std::span<const blob_result> args) = 0;

        virtual int32_t create_view_model(string_view kind) = 0;
        virtual int32_t push_view_model(shared_ptr<view_model>) = 0;
        virtual shared_ptr<view_model> get_view_model(int32_t id) = 0;
        virtual void free_view_model(int32_t) = 0;
    };

    explicit view_model(int32_t idval = 0) noexcept;

    view_model(view_model const&) = delete;

    virtual ~view_model() = default;

    virtual void release() { if (auto mng = get_manager(); mng) mng->free_view_model(id()); }

    virtual shared_ptr<view_model> shared_self() = 0;

    virtual weak_ptr<view_model> weak_self() = 0;

    inline void set_id(int32_t idval) noexcept { id_ = idval; }
    inline int32_t id() const noexcept { return id_; }

    void extends(int32_t baseid);

    // invocable
    bool has_method(string_view methodname) const override;
    bool try_invoke(string_view methodname, span<const blob_result> args, smart_blob& result) noexcept override;
    bool try_get_property(string_view propname, smart_blob& result) const override;
    bool try_set_property(string_view propname, blob_result const& val) override;

    template<class Archive>
    void serialize_properties(Archive& ar, std::initializer_list<cstring_view> l);

    // events
    //template <typename ... ArgsT>
    //response_item ask_request(int16_t btns, message_type mt, ArgsT const& ... args);

    //void push_event(uint32_t request_id, response_item);
    //bool wait_for_response(uint32_t request_id, response_item& resp);

    void async_cancel();
    void cancel();

    // the view is freed (efs_service::free_view_model, close): queued operations are dropped; a view running work of
    // its own outside do_serialised_op stops it too (file_content_view: its algorithm run)
    virtual void final_cancel();

    template <typename F>
    void post(F&& f);

    template <typename RT, typename T, typename ... FArgsT, typename ... ArgsT>
    void do_post(RT(T::* f)(FArgsT ...), ArgsT && ... args);

    template <typename F>
    void do_serialised_op(F&& f);

    template <typename F>
    void do_serialised_cmd(F&& f);

    virtual shared_ptr<manager> get_manager() const = 0;
    virtual void set_manager(shared_ptr<manager>) = 0;

    // properties routine
    void on_property_change(string_view propname) noexcept override;

    // set event listener
    template <typename HandlerT>
    requires requires { std::declval<invocation::event_emitter&>().subscribe(std::declval<HandlerT>()); }
    inline auto set_on_change(HandlerT && cbinv) { return on_change_emitter_.subscribe(std::forward<HandlerT>(cbinv)); }
    inline void remove_on_change(size_t cb_id) { on_change_emitter_.unsubscribe(cb_id); }
    size_t subscribe_on_change(shared_ptr<invocation::callable> cb);

    void on_state_change(status_type st, std::initializer_list<const blob_result> args) noexcept;
    void on_state_change(span<const blob_result> args) noexcept;

    //smart_blob call_method(string_view name, blob_result args) const;
    //smart_blob do_call_method(string_view name, span<const blob_result> args) const;
    //smart_blob do_call_method(string_view name, std::initializer_list<const blob_result> args) const
    //{ return do_call_method(name, span{ args }); }

    //smart_blob get_method(string_view name) const;
    //void set_method(string_view name, string_view propname, blob_result val);

    // test method
    string_view echo_method(string_view arg) const;

protected:
    // invocation routine
    static void do_registration(registrar_type&);

protected:
    invocation::event_emitter on_change_emitter_;

    fibers::mutex ev_mtx_;
    fibers::condition_variable ev_cv_;
    //boost::unordered_map<uint32_t, response_item> ev_resps_;

    //mutable fibers::mutex props_mtx_;
    //using fn_property_holder = automatic_polymorphic<invocation::fn_property, 4 * sizeof(void*)>;
    //boost::unordered_map<std::string, boost::variant<blob_result, fn_property_holder>, hasher> properties_;

    //  + sizeof(function<void()>)
    //using method_holder = automatic_polymorphic<method, sizeof(void*)>;

    //mutable fibers::mutex methods_mtx_;
    //boost::unordered_map<std::string, method_holder, hasher> methods_;

    std::set<int32_t> bases_;

    scheduler_task_handle th_;
    fibers::mutex opmtx_;
    cancel_flag_type cancel_reqs_ {0};

    uint64_t locked_ : 1;

    int32_t id_;
};

template <std::derived_from<view_model> BaseT>
class final_view_model 
    : public BaseT
    , public enable_shared_from_this<final_view_model<BaseT>>
{
public:
    final_view_model() = default;

    template <typename... ArgsT>
    explicit final_view_model(shared_ptr<view_model::manager> mng, ArgsT&&... args)
        : BaseT{ std::forward<ArgsT>(args)... }, mng_{ std::move(mng) }
    {}

    shared_ptr<view_model::manager> get_manager() const override final { return mng_.lock(); }
    void set_manager(shared_ptr<view_model::manager> mng) noexcept override final { mng_ = mng; }

    shared_ptr<view_model> shared_self() override final
    {
        return this->shared_from_this();
    }

    weak_ptr<view_model> weak_self() override final
    {
        return this->weak_from_this();
    }

    // invocable
    std::type_index get_type_index() const override { return typeid(BaseT); }

private:
    weak_ptr<view_model::manager> mng_;
};

}
