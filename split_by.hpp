#pragma once

#include <functional>
#include <ranges>

namespace std::ranges {

template<class F, class I>
concept indirect_unary_predicate_object = indirect_unary_predicate<F, I> && is_object_v<F>;

template<class T>
using movable_box =
#ifdef __clang__
  __movable_box<T>;
#elif defined(__GNUC__)
  __detail::__box<T>;
#endif

template<class T>
using non_propagating_cache =
#ifdef __clang__
  __non_propagating_cache<T>;
#elif defined(__GNUC__)
  __detail::__non_propagating_cache<T>;
#endif

template<view V, indirect_unary_predicate_object<iterator_t<V>> Pred>
  requires input_range<V>
struct split_by_view : view_interface<split_by_view<V, Pred>> {
  V base_ = V();
  movable_box<Pred> pred_;
  non_propagating_cache<iterator_t<V>> current_;

  struct inner_iterator {
    split_by_view* parent_ = nullptr;
    constexpr explicit inner_iterator(split_by_view* parent) : parent_(parent) { }

    using iterator_concept = input_iterator_tag;
    using difference_type = range_difference_t<V>;
    using value_type = range_value_t<V>;

    inner_iterator(inner_iterator&&) = default;
    inner_iterator& operator=(inner_iterator&&) = default;

    constexpr const iterator_t<V>&
    base() const& {
      return *parent_->current_;
    }

    constexpr range_reference_t<V>
    operator*() const {
      return **parent_->current_;
    }

    constexpr inner_iterator&
    operator++() {
      ++*parent_->current_;
      return *this;
    }

    constexpr void
    operator++(int) {
      ++*this;
    }

    friend constexpr bool
    operator==(const inner_iterator& x, default_sentinel_t) {
      const auto& current = *x.parent_->current_;
      return current == ranges::end(x.parent_->base_) || invoke(*x.parent_->pred_, *current);
    }

    friend constexpr range_rvalue_reference_t<V>
    iter_move(const inner_iterator& i) noexcept(noexcept(ranges::iter_move(*i.parent_->current_))) {
      return ranges::iter_move(*i.parent_->current_);
    }

    friend constexpr void
    iter_swap(const inner_iterator& x,
              const inner_iterator& y) noexcept(noexcept(ranges::iter_swap(*x.parent_->current_,
                                                                           *y.parent_->current_)))
      requires indirectly_swappable<iterator_t<V>>
    {
      ranges::iter_swap(*x.parent_->current_, *y.parent_->current_);
    }
  };

  struct outer_iterator {
    split_by_view* parent_ = nullptr;
    bool has_segment_ = false;
    constexpr outer_iterator(split_by_view* parent, bool has_segment)
      : parent_(parent), has_segment_(has_segment) { }

    using iterator_concept = input_iterator_tag;
    using difference_type = range_difference_t<V>;
    using value_type = subrange<inner_iterator, default_sentinel_t>;

    outer_iterator(outer_iterator&&) = default;
    outer_iterator& operator=(outer_iterator&&) = default;

    constexpr value_type
    operator*() const {
      return {inner_iterator{parent_}, {}};
    }

    constexpr outer_iterator&
    operator++() {
      const auto end = ranges::end(parent_->base_);
      auto& current = *parent_->current_;
      current = ranges::find_if(std::move(current), end, std::ref(*parent_->pred_));
      if (current == end) {
        has_segment_ = false;
        return *this;
      }
      current = ranges::find_if_not(std::move(current), end, std::ref(*parent_->pred_));
      has_segment_ = true;
      return *this;
    }

    constexpr void
    operator++(int) {
      ++*this;
    }

    friend constexpr bool
    operator==(const outer_iterator& x, default_sentinel_t) noexcept {
      return !x.has_segment_;
    }
  };

  split_by_view()
    requires default_initializable<V> && default_initializable<Pred>
  = default;

  constexpr explicit split_by_view(V base, Pred pred)
    : base_(std::move(base)), pred_(in_place, std::move(pred)) { }

  constexpr V
  base() const&
    requires copy_constructible<V>
  {
    return base_;
  }

  constexpr V
  base() && {
    return std::move(base_);
  }

  constexpr const Pred&
  pred() const {
    return *pred_;
  }

  constexpr auto
  begin() {
  #ifdef __clang__
    current_.__emplace(ranges::begin(base_));
  #elif defined(__GNUC__)
    current_ = ranges::begin(base_);
  #endif
    // An empty source has no segments; otherwise the first segment exists (it may be empty).
    return outer_iterator{this, *current_ != ranges::end(base_)};
  }

  constexpr default_sentinel_t
  end() const noexcept {
    return default_sentinel;
  }
};  // namespace std::ranges

template<view V, indirect_unary_predicate_object<iterator_t<V>> Pred>
  requires forward_range<V>
struct split_by_view<V, Pred> : view_interface<split_by_view<V, Pred>> {
  V base_ = V();
  movable_box<Pred> pred_;

  constexpr subrange<iterator_t<V>>
  find_next(iterator_t<V> it) {
    const auto end = ranges::end(base_);
    auto delim_begin = ranges::find_if(it, end, std::ref(*pred_));
    if (delim_begin == end)
      return {delim_begin, delim_begin};
    auto delim_end = ranges::find_if_not(delim_begin, end, std::ref(*pred_));
    return {delim_begin, delim_end};
  }

  struct iterator {
    split_by_view* parent_ = nullptr;
    iterator_t<V> current_ = iterator_t<V>();
    subrange<iterator_t<V>> next_ = subrange<iterator_t<V>>();
    bool trailing_empty_ = false;

    constexpr iterator(split_by_view* parent, iterator_t<V> current, subrange<iterator_t<V>> next)
      : parent_(parent), current_(current), next_(next) { }

    using iterator_concept = forward_iterator_tag;
    using iterator_category = input_iterator_tag;
    using value_type = subrange<iterator_t<V>>;
    using difference_type = range_difference_t<V>;

    iterator() = default;

    constexpr iterator_t<V>
    base() const {
      return current_;
    }

    constexpr value_type
    operator*() const {
      return {current_, next_.begin()};
    }

    constexpr iterator&
    operator++() {
      current_ = next_.begin();
      if (current_ != ranges::end(parent_->base_)) {
        current_ = next_.end();
        if (current_ == ranges::end(parent_->base_)) {
          // The input ends with a delimiter run: one more (empty) segment.
          trailing_empty_ = true;
          next_ = {current_, current_};
        } else
          next_ = parent_->find_next(current_);
      } else
        trailing_empty_ = false;
      return *this;
    }

    constexpr iterator
    operator++(int) {
      auto tmp = *this;
      ++*this;
      return tmp;
    }

    friend constexpr bool
    operator==(const iterator& x, const iterator& y) {
      return x.current_ == y.current_ && x.trailing_empty_ == y.trailing_empty_;
    }
  };

  struct sentinel {
    sentinel_t<V> end_ = sentinel_t<V>();
    constexpr explicit sentinel(sentinel_t<V> end) : end_(end) { }

    sentinel() = default;

    friend constexpr bool
    operator==(const iterator& x, const sentinel& y) {
      return x.current_ == y.end_ && !x.trailing_empty_;
    }
  };

 public:
  split_by_view()
    requires std::default_initializable<V> && std::default_initializable<Pred>
  = default;

  constexpr explicit split_by_view(V base, Pred pred)
    : base_(std::move(base)), pred_(in_place, std::move(pred)) { }

  constexpr V
  base() const&
    requires std::copy_constructible<V>
  {
    return base_;
  }

  constexpr V
  base() && {
    return std::move(base_);
  }

  constexpr const Pred&
  pred() const {
    return *pred_;
  }

  constexpr iterator
  begin() {
    // TODO: In order to provide the amortized constant time complexity required by the range
    // concept, this function caches the result within the split_by_view for use on subsequent
    // calls.
    return {this, ranges::begin(base_), find_next(ranges::begin(base_))};
  }

  constexpr auto
  end() {
    if constexpr (common_range<V>)
      return iterator(this, ranges::end(base_), {});
    else
      return sentinel(ranges::end(base_));
  }
};

template<class R, class Pred>
split_by_view(R&&, Pred) -> split_by_view<views::all_t<R>, Pred>;

namespace views {
#ifdef __clang__
namespace __split_by {
struct __fn {
  template<class _Range, class _Pred>
  [[nodiscard]] constexpr auto
  operator()(_Range&& __range, _Pred&& __pred) const noexcept(
    noexcept(/**/ split_by_view(std::forward<_Range>(__range), std::forward<_Pred>(__pred))))
    -> decltype(/*--*/ split_by_view(std::forward<_Range>(__range), std::forward<_Pred>(__pred))) {
    return /*-------------*/ split_by_view(std::forward<_Range>(__range),
                                           std::forward<_Pred>(__pred));
  }

  template<class _Pred>
    requires constructible_from<decay_t<_Pred>, _Pred>
  [[nodiscard]] constexpr auto
  operator()(_Pred&& __pred) const noexcept(is_nothrow_constructible_v<decay_t<_Pred>, _Pred>) {
    return __pipeable(std::__bind_back(*this, std::forward<_Pred>(__pred)));
  }
};
}  // namespace __split_by
inline namespace __cpo {
inline constexpr auto split_by = __split_by::__fn{};
}  // namespace __cpo
#elif defined(__GNUC__)
namespace __detail {
template<typename _Range, typename _Pred>
concept __can_split_by_view =
  requires { split_by_view(std::declval<_Range>(), std::declval<_Pred>()); };
}  // namespace __detail

struct _SplitBy : __adaptor::_RangeAdaptor<_SplitBy> {
  template<viewable_range _Range, typename _Pred>
    requires __detail::__can_split_by_view<_Range, _Pred>
  constexpr auto
  operator() [[nodiscard]] (_Range&& __r, _Pred&& __pred) const {
    return split_by_view(std::forward<_Range>(__r), std::forward<_Pred>(__pred));
  }

  using __adaptor::_RangeAdaptor<_SplitBy>::operator();
  static constexpr int _S_arity = 2;
  static constexpr bool _S_has_simple_extra_args = true;
};
inline constexpr _SplitBy split_by;
#endif
}  // namespace views

}  // namespace std::ranges
