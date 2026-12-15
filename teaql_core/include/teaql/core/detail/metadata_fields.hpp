#pragma once
#include <teaql/memory/scoped.hpp>
#include <concepts>
#include <string_view>
#include <type_traits>

namespace teaql::detail {
// Unlike unique_ptr, const metadata must propagate const to its parent handle.
template <class T>
class MetadataParent {
public:
    using allocator_type = Allocator;

    explicit MetadataParent(Memory resource) noexcept : resource_(resource) {}

    MetadataParent(std::allocator_arg_t, Allocator a, ScopedBox<T> value)
        : resource_(a.resource()) {
        value_ = value && value->memory_resource() != a.resource()
                     ? make_box<T>(a.resource(), *value)
                     : std::move(value);
    }

    MetadataParent(std::allocator_arg_t, Allocator a, const MetadataParent& other)
        : resource_(a.resource()) {
        if (other) {
            value_ = make_box<T>(a.resource(), *other);
        }
    }

    MetadataParent(const MetadataParent&) = delete;
    MetadataParent(MetadataParent&&) noexcept = default;

    MetadataParent(std::allocator_arg_t, Allocator a, MetadataParent&& other)
        : resource_(a.resource()) {
        *this = std::move(other);
    }

    MetadataParent& operator=(MetadataParent&& other) {
        if (this != &other) {
            if (resource_ == other.resource_) {
                value_ = std::move(other.value_);
                return *this;
            }
            auto copy = other ? make_box<T>(resource_, *other) : ScopedBox<T>{};
            value_ = std::move(copy);
            other.reset();
        }
        return *this;
    }

    MetadataParent& operator=(ScopedBox<T> value) {
        value_ = value && value->memory_resource() != resource_ ? make_box<T>(resource_, *value)
                                                                : std::move(value);
        return *this;
    }

    Memory memory_resource() const noexcept {
        return resource_;
    }

    explicit operator bool() const noexcept {
        return bool(value_);
    }

    const T* get() const noexcept {
        return value_.get();
    }

    T* get() noexcept {
        return value_.get();
    }

    const T* operator->() const noexcept {
        return get();
    }

    T* operator->() noexcept {
        return get();
    }

    const T& operator*() const {
        return *value_;
    }

    T& operator*() {
        return *value_;
    }

    void reset() noexcept {
        value_.reset();
    }

private:
    Memory resource_;
    ScopedBox<T> value_;
};

template <class>
struct MetadataMemberType;

template <class Data, class T>
struct MetadataMemberType<T Data::*> {
    using type = T;
};
template <class Owner, auto Member>
class MetadataField;
template <class T>
inline constexpr bool is_metadata_field = false;
template <class Owner, auto Member>
inline constexpr bool is_metadata_field<MetadataField<Owner, Member>> = true;

template <class T>
decltype(auto) metadata_operand(T&& value)
    requires(!is_metadata_field<std::remove_cvref_t<T>>)
{
    return std::forward<T>(value);
}

template <class Owner, auto Member>
decltype(auto) metadata_operand(const MetadataField<Owner, Member>& value) {
    return value.read();
}

// Legacy member syntax delegates to one COW payload. New internal consumers
// prefer the descriptor's read() view at concrete-container/template boundaries.
template <class Owner, auto Member>
class MetadataField {
public:
    using value_type = typename MetadataMemberType<decltype(Member)>::type;

    explicit MetadataField(Owner& owner) noexcept : owner_(&owner) {}

    MetadataField(const MetadataField&) = delete;

    MetadataField& operator=(const MetadataField& other) {
        return replace_value(other.read());
    }

    template <class T>
    MetadataField& operator=(T&& value) {
        return replace_value(metadata_operand(std::forward<T>(value)));
    }

    const value_type& read() const {
        return owner_->read().*Member;
    }

    value_type& write() {
        return owner_->edit().*Member;
    }

    operator value_type() const
        requires(std::is_trivially_copyable_v<value_type>)
    {
        return read();
    }

    operator const value_type&() const
        requires(!std::is_trivially_copyable_v<value_type>)
    {
        return read();
    }

    operator value_type&() &
        requires(!std::is_trivially_copyable_v<value_type>)
    {
        return write();
    }

    operator std::string_view() const
        requires(std::same_as<value_type, String>)
    {
        return read();
    }

    explicit operator bool() const
        requires(!std::same_as<value_type, bool> &&
                 requires(const value_type& v) { static_cast<bool>(v); })
    {
        return static_cast<bool>(read());
    }

    template <class T>
    friend bool operator==(const MetadataField& left, const T& right)
        requires requires { left.read() == metadata_operand(right); }
    {
        return left.read() == metadata_operand(right);
    }

    template <class T>
    friend auto operator<=>(const MetadataField& left, const T& right)
        requires requires { left.read() <=> metadata_operand(right); }
    {
        return left.read() <=> metadata_operand(right);
    }

    auto get_allocator() const
        requires requires(const value_type& v) { v.get_allocator(); }
    {
        return read().get_allocator();
    }

    auto size() const
        requires requires(const value_type& v) { v.size(); }
    {
        return read().size();
    }

    bool empty() const
        requires requires(const value_type& v) { v.empty(); }
    {
        return read().empty();
    }

    auto begin() const
        requires requires(const value_type& v) { v.begin(); }
    {
        return read().begin();
    }

    auto end() const
        requires requires(const value_type& v) { v.end(); }
    {
        return read().end();
    }

    auto begin()
        requires requires(value_type& v) { v.begin(); }
    {
        return write().begin();
    }

    auto end()
        requires requires(value_type& v) { v.end(); }
    {
        return write().end();
    }

    auto cbegin() const
        requires requires(const value_type& v) { v.cbegin(); }
    {
        return read().cbegin();
    }

    auto cend() const
        requires requires(const value_type& v) { v.cend(); }
    {
        return read().cend();
    }

    auto rbegin() const
        requires requires(const value_type& v) { v.rbegin(); }
    {
        return read().rbegin();
    }

    auto rend() const
        requires requires(const value_type& v) { v.rend(); }
    {
        return read().rend();
    }

    auto rbegin()
        requires requires(value_type& v) { v.rbegin(); }
    {
        return write().rbegin();
    }

    auto rend()
        requires requires(value_type& v) { v.rend(); }
    {
        return write().rend();
    }

    decltype(auto) front() const
        requires requires(const value_type& v) { v.front(); }
    {
        return read().front();
    }

    decltype(auto) back() const
        requires requires(const value_type& v) { v.back(); }
    {
        return read().back();
    }

    decltype(auto) front()
        requires requires(value_type& v) { v.front(); }
    {
        return write().front();
    }

    decltype(auto) back()
        requires requires(value_type& v) { v.back(); }
    {
        return write().back();
    }

    auto data() const
        requires requires(const value_type& v) { v.data(); }
    {
        return read().data();
    }

    auto data()
        requires requires(value_type& v) { v.data(); }
    {
        return write().data();
    }

    template <class Index>
    decltype(auto) operator[](Index index) const {
        return read()[index];
    }

    template <class Index>
    decltype(auto) operator[](Index index) {
        return write()[index];
    }

    template <class... Args>
    decltype(auto) at(Args&&... args) const {
        return read().at(std::forward<Args>(args)...);
    }

    template <class... Args>
    decltype(auto) at(Args&&... args) {
        return write().at(std::forward<Args>(args)...);
    }

    template <class... Args>
    decltype(auto) emplace_back(Args&&... args) {
        return write().emplace_back(std::forward<Args>(args)...);
    }

    template <class... Args>
    decltype(auto) push_back(Args&&... args) {
        return write().push_back(std::forward<Args>(args)...);
    }

    void pop_back()
        requires requires(value_type& v) { v.pop_back(); }
    {
        write().pop_back();
    }

    template <class... Args>
    decltype(auto) emplace(Args&&... args) {
        return write().emplace(std::forward<Args>(args)...);
    }

    template <class... Args>
    decltype(auto) insert(Args&&... args) {
        return write().insert(std::forward<Args>(args)...);
    }

    template <class... Args>
    decltype(auto) erase(Args&&... args) {
        return write().erase(std::forward<Args>(args)...);
    }

    template <class... Args>
    void reserve(Args&&... args) {
        write().reserve(std::forward<Args>(args)...);
    }

    template <class... Args>
    void resize(Args&&... args) {
        write().resize(std::forward<Args>(args)...);
    }

    template <class T>
    void swap(T& other) {
        write().swap(other);
    }

    void clear()
        requires requires(value_type& v) { v.clear(); }
    {
        write().clear();
    }

    void reset()
        requires requires(value_type& v) { v.reset(); }
    {
        write().reset();
    }

    bool has_value() const
        requires requires(const value_type& v) { v.has_value(); }
    {
        return read().has_value();
    }

    template <class T>
    auto value_or(T&& fallback) const {
        return read().value_or(std::forward<T>(fallback));
    }

    decltype(auto) operator*() const
        requires requires(const value_type& v) { *v; }
    {
        return *read();
    }

    decltype(auto) operator*()
        requires requires(value_type& v) { *v; }
    {
        return *write();
    }

    auto get() const
        requires requires(const value_type& v) { v.get(); }
    {
        return read().get();
    }

    auto get()
        requires requires(value_type& v) { v.get(); }
    {
        return write().get();
    }

    auto operator->() const
        requires(std::is_pointer_v<value_type> || requires(const value_type& v) { v.operator->(); })
    {
        if constexpr (std::is_pointer_v<value_type>) {
            return read();
        }
        if constexpr (!(std::is_pointer_v<value_type>)) {
            return read().operator->();
        }
    }

    auto operator->()
        requires(std::is_pointer_v<value_type> || requires(value_type& v) { v.operator->(); })
    {
        if constexpr (std::is_pointer_v<value_type>) {
            return read();
        }
        if constexpr (!(std::is_pointer_v<value_type>)) {
            return write().operator->();
        }
    }

    template <class... Args>
        requires requires(value_type& value, Args&&... args) {
            value.assign(std::forward<Args>(args)...);
        }
    MetadataField& assign(Args&&... args) {
        write().assign(std::forward<Args>(args)...);
        return *this;
    }

    template <class... Args>
        requires requires(value_type& value, Args&&... args) {
            value.append(std::forward<Args>(args)...);
        }
    MetadataField& append(Args&&... args) {
        write().append(std::forward<Args>(args)...);
        return *this;
    }

    template <class T>
        requires requires(value_type& value, T&& extra) { value += std::forward<T>(extra); }
    MetadataField& operator+=(T&& value) {
        write() += std::forward<T>(value);
        return *this;
    }

private:
    template <class T>
    MetadataField& replace_value(T&& value) {
        auto r = owner_->memory_resource();
        auto replacement = [&]() -> value_type {
            if constexpr (std::same_as<std::remove_cvref_t<T>, value_type>) {
                if constexpr (std::is_lvalue_reference_v<T>) {
                    return clone_in(r, value);
                }
                if constexpr (!(std::is_lvalue_reference_v<T>)) {
                    return move_in(r, std::move(value));
                }
            }
            if constexpr (!(std::same_as<std::remove_cvref_t<T>, value_type>)) {
                return std::make_obj_using_allocator<value_type>(Allocator(r),
                                                                 std::forward<T>(value));
            }
        }();
        static_assert(std::is_nothrow_move_constructible_v<value_type>);
        auto& target = owner_->writable(false).*Member;
        std::destroy_at(&target);
        std::construct_at(&target, std::move(replacement));
        return *this;
    }

    Owner* owner_;
};
}
