// test_split_by_view.cpp
//
// Standalone runtime/concept tests for split_by_view.
// Adjust the include below to the filename containing your implementation.

#include <algorithm>
#include <cassert>
#include <print>
#include <sstream>
#include <vector>
#include "split_by.hpp"

namespace ranges = std::ranges;
namespace views = std::ranges::views;

struct is_zero {
  constexpr bool
  operator()(int x) const {
    return x == 0;
  }
};

struct is_negative {
  constexpr bool
  operator()(int x) const {
    return x < 0;
  }
};

struct equals_value {
  int value;

  constexpr bool
  operator()(int x) const {
    return x == value;
  }
};

template<class R>
std::vector<std::vector<int>>
collect(R&& r) {
  std::vector<std::vector<int>> result;

  for (auto&& segment : r) {
    auto& values = result.emplace_back();
    for (int x : segment)
      values.push_back(x);
  }

  return result;
}

void
assert_segments(const std::vector<std::vector<int>>& actual,
                const std::vector<std::vector<int>>& expected) {
  assert(actual == expected);
}

// Verify both outer and inner iterator concepts for the two specializations.
void
test_iterator_concepts() {
  using forward_view = decltype(views::split_by(std::declval<std::vector<int>&>(), is_zero{}));
  using input_view =
    decltype(views::split_by(std::declval<ranges::istream_view<int>>(), is_zero{}));

  static_assert(ranges::view<forward_view>);
  static_assert(ranges::forward_range<forward_view>);
  static_assert(ranges::input_range<input_view>);
  static_assert(!ranges::forward_range<input_view>);

  using forward_iterator = ranges::iterator_t<forward_view>;
  using input_iterator = ranges::iterator_t<input_view>;

  static_assert(std::forward_iterator<forward_iterator>);
  static_assert(std::input_iterator<input_iterator>);
  static_assert(std::default_initializable<forward_iterator>);

  using forward_inner = decltype(*std::declval<forward_iterator&>());
  using input_inner = decltype(*std::declval<input_iterator&>());

  static_assert(ranges::forward_range<forward_inner>);
  static_assert(ranges::input_range<input_inner>);
  static_assert(std::input_iterator<ranges::iterator_t<input_inner>>);
  static_assert(
    std::sentinel_for<ranges::sentinel_t<input_inner>, ranges::iterator_t<input_inner>>);
}

void
test_basic_split() {
  {
    std::vector<int> input{1, 0, 2, 0, 3};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{1}, {2}, {3}});
  }
  {
    std::vector<int> input{1, 2, 3};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{1, 2, 3}});
  }
  {
    std::vector<int> input{};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {});
  }
  {
    std::vector<int> input{1};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{1}});
  }
  {
    std::vector<int> input{0};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{}, {}});
  }
}

void
test_empty_segments_and_delimiter_runs() {
  {
    std::vector<int> input{0, 1, 2, 3};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{}, {1, 2, 3}});
  }
  {
    std::vector<int> input{1, 2, 3, 0};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{1, 2, 3}, {}});
  }
  {
    std::vector<int> input{1, 0, 0, 0, 2};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{1}, {2}});
  }
  {
    std::vector<int> input{0, 0, 1, 0, 0};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{}, {1}, {}});
  }
  {
    std::vector<int> input{0, 0, 0};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{}, {}});
  }
  {
    std::vector<int> input{1, 0, 0, 2, 0, 0, 3, 0, 0};
    auto v = views::split_by(input, is_zero{});
    assert_segments(collect(v), {{1}, {2}, {3}, {}});
  }
}

void
test_predicates() {
  {
    std::vector<int> input{1, -1, -2, 2, -3, 3};
    auto v = views::split_by(input, is_negative{});
    assert_segments(collect(v), {{1}, {2}, {3}});
  }
  {
    std::vector<int> input{1, 2, 3, 4, 5};
    auto v = views::split_by(input, [](int x) { return x % 2 == 0; });
    assert_segments(collect(v), {{1}, {3}, {5}});
  }
  {
    std::vector<int> input{2, 4, 6, 1, 3, 5, 8, 10};
    auto v = views::split_by(input, [](int x) { return x % 2 == 0; });
    assert_segments(collect(v), {{}, {1, 3, 5}, {}});
  }
  {
    std::vector<int> input{1, 2, 3, 4, 5};
    auto v = views::split_by(input, equals_value{3});
    assert_segments(collect(v), {{1, 2}, {4, 5}});
    assert(v.pred().value == 3);
  }
}

void
test_istream_view() {
  {
    std::istringstream stream{"1 0 2 0 3"};
    auto input = ranges::istream_view<int>(stream);
    auto v = views::split_by(std::move(input), is_zero{});

    static_assert(ranges::input_range<decltype(v)>);
    static_assert(!ranges::forward_range<decltype(v)>);
    assert_segments(collect(v), {{1}, {2}, {3}});
  }
  {
    std::istringstream stream{"0 0 1 0 0"};
    auto input = ranges::istream_view<int>(stream);
    auto v = views::split_by(std::move(input), is_zero{});
    assert_segments(collect(v), {{}, {1}, {}});
  }
  {
    std::istringstream stream{""};
    auto input = ranges::istream_view<int>(stream);
    auto v = views::split_by(std::move(input), is_zero{});
    assert_segments(collect(v), {});
  }
  {
    std::istringstream stream{"0 0 0"};
    auto input = ranges::istream_view<int>(stream);
    auto v = views::split_by(std::move(input), is_zero{});
    assert_segments(collect(v), {{}, {}});
  }
  {
    std::istringstream stream{"1 2 3 4 5"};
    auto input = ranges::istream_view<int>(stream);
    auto v = views::split_by(std::move(input), is_zero{});
    assert_segments(collect(v), {{1, 2, 3, 4, 5}});
  }
}

void
test_istream_manual_iteration() {
  std::istringstream stream{"1 0 2 0 3"};
  auto input = ranges::istream_view<int>(stream);
  auto v = views::split_by(std::move(input), is_zero{});

  auto outer = v.begin();
  auto last = v.end();

  assert(outer != last);
  {
    auto segment = *outer;
    auto inner = segment.begin();
    assert(*inner == 1);
    ++inner;
    assert(inner == segment.end());
  }

  ++outer;
  assert(outer != last);
  {
    auto segment = *outer;
    auto inner = segment.begin();
    assert(*inner == 2);
    ++inner;
    assert(inner == segment.end());
  }

  ++outer;
  assert(outer != last);
  {
    auto segment = *outer;
    auto inner = segment.begin();
    assert(*inner == 3);
    ++inner;
    assert(inner == segment.end());
  }

  ++outer;
  assert(outer == last);
}

template<class R>
std::vector<int>
collect_one(R&& segment) {
  std::vector<int> result;
  for (int x : segment)
    result.push_back(x);
  return result;
}

void
test_istream_single_pass_and_trailing_empty() {
  std::istringstream stream{"1 0 2 0 3 0"};
  auto input = ranges::istream_view<int>(stream);
  auto v = views::split_by(std::move(input), is_zero{});

  auto outer = v.begin();
  auto last = v.end();

  assert(outer != last);
  {
    auto segment = *outer;
    assert(collect_one(segment) == std::vector<int>{1});
  }
  ++outer;

  assert(outer != last);
  {
    auto segment = *outer;
    assert(collect_one(segment) == std::vector<int>{2});
  }
  ++outer;

  assert(outer != last);
  {
    auto segment = *outer;
    assert(collect_one(segment) == std::vector<int>{3});
  }
  ++outer;

  assert(outer != last);
  {
    auto segment = *outer;
    assert(segment.begin() == segment.end());
  }
  ++outer;
  assert(outer == last);
}

void
test_non_common_range() {
  {
    std::vector<int> input{1, 0, 2, 0, 3, 4};
    auto base = input | views::take_while([](int x) { return x != 4; });

    static_assert(ranges::forward_range<decltype(base)>);
    static_assert(!ranges::common_range<decltype(base)>);

    auto v = views::split_by(base, is_zero{});
    assert_segments(collect(v), {{1}, {2}, {3}});
  }
  {
    std::vector<int> input{1, 0, 0, 2};
    auto base = input | views::take_while([](int x) { return x != 2; });
    auto v = views::split_by(base, is_zero{});
    assert_segments(collect(v), {{1}, {}});
  }
}

void
test_forward_multi_pass() {
  std::vector<int> input{1, 0, 2, 0, 3};
  auto v = views::split_by(input, is_zero{});

  auto first = v.begin();
  auto second = first;

  assert(first == second);
  ++first;
  assert(first != second);

  assert(*(*second).begin() == 1);
  assert(*(*first).begin() == 2);

  ++second;
  assert(first == second);
}

void
test_common_range_and_end() {
  {
    std::vector<int> input{1, 0, 2};
    auto v = views::split_by(input, is_zero{});

    static_assert(ranges::common_range<decltype(v)>);

    auto it = v.begin();
    auto last = v.end();
    assert(it != last);
    ++it;
    assert(it != last);
    ++it;
    assert(it == last);
  }
  {
    std::vector<int> input{1, 0};
    auto v = views::split_by(input, is_zero{});

    auto it = v.begin();
    ++it;
    assert(it != v.end());
    assert((*it).empty());
    ++it;
    assert(it == v.end());
  }
}

void
test_accessors() {
  {
    std::vector<int> input{1, 0, 2};
    auto v = views::split_by(input, is_zero{});

    auto base = v.base();
    assert(ranges::equal(base, input));
    assert(v.pred()(0));
    assert(!v.pred()(1));
  }
  {
    std::vector<int> input{1, 0, 2};
    auto v = views::split_by(input, is_zero{});

    auto base = std::move(v).base();
    assert(ranges::equal(base, input));
  }
}

void
test_pipe_syntax() {
  std::vector<int> input{1, 0, 2, 0, 3};
  auto v = input | views::split_by(is_zero{});
  assert_segments(collect(v), {{1}, {2}, {3}});
}

void
test_iter_move_and_swap() {
  {
    std::vector<int> input{1, 0, 2};
    auto v = views::split_by(input, is_zero{});

    auto outer = v.begin();
    auto inner = (*outer).begin();

    static_assert(std::same_as<decltype(ranges::iter_move(inner)), int&&>);
    assert(ranges::iter_move(inner) == 1);
  }
  {
    std::vector<int> input{1, 2, 0};
    auto v = views::split_by(input, is_zero{});

    auto outer = v.begin();
    auto segment = *outer;
    auto first = segment.begin();
    auto second = first;
    ++second;

    ranges::iter_swap(first, second);
    assert(input[0] == 2);
    assert(input[1] == 1);
  }
}

void
test(std::string s, auto lambda, std::vector<std::string> v) {
  auto r1 = s | std::views::split_by(lambda) | std::ranges::to<std::vector<std::string>>();
  assert(r1 == v);
  auto is = std::istringstream(s);
  is >> std::noskipws;
  auto r2 = std::views::istream<char>(is) | std::views::split_by(lambda) |
    std::ranges::to<std::vector<std::string>>();
  assert(r2 == v);
}

void
test_string_split() {
  test("a,,,b,,,,c", [](char c) { return c == ','; }, {"a", "b", "c"});

  // Leading and trailing delimiter runs.
  test(",,,a,,,b,,,,", [](char c) { return c == ','; }, {"", "a", "b", ""});

  // Whitespace-separated words.
  test("hello   world\tfrom\nC++",
       [](char c) { return std::isspace(static_cast<unsigned char>(c)); },
       {"hello", "world", "from", "C++"});

  // All characters match the predicate.
  test(",,,,", [](char c) { return c == ','; }, {"", ""});

  // Empty input.
  test("", [](char c) { return c == ','; }, {});

  // Whitespace-separated words.
  test("now  is \t the\ttime", (int (*)(int))&std::isspace, {"now", "is", "the", "time"});
}

void
test_split_vs_split_by_impl(std::string_view s) {
  auto is_comma = [](char c) { return c == ','; };
  std::println("{::?s} {::?s}", s | std::views::split(','), s | std::views::split_by(is_comma));
}

void
test_split_vs_split_by() {
  test_split_vs_split_by_impl("");
  test_split_vs_split_by_impl("a");
  test_split_vs_split_by_impl(",");
  test_split_vs_split_by_impl(",,,");
  test_split_vs_split_by_impl("a,,b");
  test_split_vs_split_by_impl(",a,");
  test_split_vs_split_by_impl(",,a,,b,,");
}

int
main() {
  test_iterator_concepts();
  test_basic_split();
  test_empty_segments_and_delimiter_runs();
  test_predicates();
  test_istream_view();
  test_istream_manual_iteration();
  test_istream_single_pass_and_trailing_empty();
  test_non_common_range();
  test_forward_multi_pass();
  test_common_range_and_end();
  test_accessors();
  test_pipe_syntax();
  test_iter_move_and_swap();
  test_string_split();
  test_split_vs_split_by();

  std::istringstream in("1 2 0 3 0 0 4 5 6");
  for (auto group :
       std::views::istream<int>(in) | std::views::split_by([](int i) { return i == 0; }))
    std::print("{} ", std::ranges::fold_left(group, 0, std::plus{}));
  // prints 3, 3 and 15 on separate lines
  std::string_view str = "the  quick \t\tbrown \n fox jumps";
  auto words = str | std::views::split_by([](unsigned char c) { return isspace(c); });
  std::print("{::?s}", words);   // prints ["the", "quick", "brown", "fox", "jumps"]
}
