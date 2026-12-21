#ifndef ANCE_UTILITY_OWNERS_TPP
#define ANCE_UTILITY_OWNERS_TPP

#include "ance/utility/Owners.h"

template<typename T>
ance::utility::Owned<T>::Owned(T& value) : value_(&value)
{}

template<typename T>
ance::utility::Owned<T>::Owned(std::unique_ptr<T>&& value) : value_(std::move(value))
{}

template<typename T>
ance::utility::Owned<T>::Owned(Owned&& value) noexcept : value_(std::move(value.value_))
{}

template<typename T>
template<typename OtherT>
    requires ance::utility::MoveConvertible<T*, OtherT*>
ance::utility::Owned<T>::Owned(Owned<OtherT>&& value) noexcept : value_(std::move(value.value_))
{}

template<typename T>
ance::utility::Owned<T>& ance::utility::Owned<T>::operator=(Owned&& value) noexcept
{
    value_ = std::move(value.value_);
    return *this;
}

template<typename T>
template<typename OtherT>
    requires ance::utility::MoveConvertible<T*, OtherT*>
ance::utility::Owned<T>& ance::utility::Owned<T>::operator=(Owned<OtherT>&& value) noexcept
{
    value_ = std::move(value.value_);
    return *this;
}

template<typename T>
T* ance::utility::Owned<T>::release(Owned&& value)
{
    return value.value_.release();
}

template<typename T>
T* ance::utility::Owned<T>::get()
{
    return value_.get();
}

template<typename T>
T const* ance::utility::Owned<T>::get() const
{
    return value_.get();
}

template<typename T>
T& ance::utility::Owned<T>::operator*()
{
    return *value_;
}

template<typename T>
T* ance::utility::Owned<T>::operator->()
{
    return value_.get();
}

template<typename T>
T const& ance::utility::Owned<T>::operator*() const
{
    return *value_;
}

template<typename T>
T const* ance::utility::Owned<T>::operator->() const
{
    return value_.get();
}

template<typename T>
ance::utility::Shared<T>::Shared(T& value) : value_(&value)
{}

template<typename T>
ance::utility::Shared<T>::Shared(std::shared_ptr<T>&& value) : value_(std::move(value))
{}

template<typename T>
ance::utility::Shared<T>::Shared(Shared&& value) noexcept
    : value_(std::move(value.value_))
{}

template<typename T>
ance::utility::Shared<T>::Shared(Shared& value) noexcept : value_(value.value_)
{}

template<typename T>
template<typename OtherT>
    requires(std::is_const_v<T> && std::same_as<T, OtherT>)
ance::utility::Shared<T>::Shared(Shared<OtherT> const& value) noexcept : value_(value.value_)
{}

template<typename T>
template<typename OtherT>
    requires ance::utility::MoveConvertible<T*, OtherT*>
ance::utility::Shared<T>::Shared(Shared<OtherT>&& value) noexcept : value_(std::move(value.value_))
{}

template<typename T>
template<typename OtherT>
    requires ance::utility::CopyConvertible<T*, OtherT*>
ance::utility::Shared<T>::Shared(Shared<OtherT>& value) noexcept : value_(value.value_)
{}

template<typename T>
template<typename OtherT>
    requires(std::is_const_v<T> && ance::utility::CopyConvertible<T*, OtherT*>)
ance::utility::Shared<T>::Shared(Shared<OtherT> const& value) noexcept : value_(value.value_)
{}

template<typename T>
ance::utility::Shared<T>& ance::utility::Shared<T>::operator=(Shared value) noexcept
{
    std::swap(value_, value.value_);
    return *this;
}

template<typename T>
template<typename OtherT>
    requires ance::utility::MoveConvertible<T*, OtherT*>
ance::utility::Shared<T>& ance::utility::Shared<T>::operator=(Shared<OtherT>&& value) noexcept
{
    value_ = std::move(value.value_);
    return *this;
}

template<typename T>
template<typename OtherT>
    requires ance::utility::CopyConvertible<T*, OtherT*>
ance::utility::Shared<T>& ance::utility::Shared<T>::operator=(Shared<OtherT>& value) noexcept
{
    value_ = value.value_;
    return *this;
}

template<typename T>
template<typename OtherT>
    requires(std::is_const_v<T> && ance::utility::CopyConvertible<T*, OtherT*>)
ance::utility::Shared<T>& ance::utility::Shared<T>::operator=(Shared<OtherT> const& value) noexcept
{
    value_ = value.value_;
    return *this;
}

template<typename T>
bool ance::utility::Shared<T>::operator==(Shared const& other) const noexcept
{
    return value_ == other.value_;
}

template<typename T>
template<typename OwnerT>
    requires(!std::is_const_v<OwnerT>)
ance::utility::Shared<T> ance::utility::Shared<T>::alias(Shared<OwnerT>& owner, T& target)
{
    assert(owner.value_);

    return Shared(std::shared_ptr<T>(owner.value_, &target));
}

template<typename T>
template<typename OwnerT>
    requires std::is_const_v<T>
ance::utility::Shared<T> ance::utility::Shared<T>::alias(
    Shared<OwnerT> const& owner,
    T&                    target
)
{
    assert(owner.value_);

    return Shared(std::shared_ptr<T>(owner.value_, &target));
}

template<typename T>
T* ance::utility::Shared<T>::get()
{
    return value_.get();
}

template<typename T>
T const* ance::utility::Shared<T>::get() const
{
    return value_.get();
}

template<typename T>
T& ance::utility::Shared<T>::operator*()
{
    return *value_;
}

template<typename T>
T* ance::utility::Shared<T>::operator->()
{
    return value_.get();
}

template<typename T>
T const& ance::utility::Shared<T>::operator*() const
{
    return *value_;
}

template<typename T>
T const* ance::utility::Shared<T>::operator->() const
{
    return value_.get();
}

template<typename T>
template<typename OtherT>
ance::utility::Shared<std::conditional_t<std::is_const_v<T>, std::add_const_t<OtherT>, OtherT>> ance::utility::Shared<T>::as()
{
    using ResultT = std::conditional_t<std::is_const_v<T>, std::add_const_t<OtherT>, OtherT>;

    auto casted = std::dynamic_pointer_cast<ResultT>(value_);

    assert(casted);

    return Shared<ResultT>(std::move(casted));
}

template<typename T>
template<typename OtherT>
ance::utility::Shared<std::add_const_t<OtherT>> ance::utility::Shared<T>::as() const
{
    using ResultT = std::add_const_t<OtherT>;

    auto casted = std::dynamic_pointer_cast<ResultT>(value_);

    assert(casted);

    return Shared<ResultT>(std::move(casted));
}

template<typename T>
template<typename OtherT>
bool ance::utility::Shared<T>::is() const
{
    return dynamic_cast<OtherT const*>(value_.get()) != nullptr;
}

#endif
