// ============================================================================
// Guideline 23: Prefer a Value-Based Implementation of Strategy and Command
// Based on "C++ Software Design" by Klaus Iglberger (Chapter 5)
//
// Compile & run (C++17 or newer, zero warnings):
//   g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 guideline23_value_based_strategy_command.cpp -o guideline23
//   ./guideline23
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// ----------------------------------------------------------------------------
// Minimal Allocation Counter (used in Section 4 to demonstrate SBO vs Heap)
// ----------------------------------------------------------------------------
namespace alloc_tracker {
    inline bool enabled = false;
    inline std::size_t count = 0;

    void reset() noexcept { count = 0; }
} // namespace alloc_tracker

#if defined(__GNUC__) || defined(__clang__)
#define G23_NOINLINE __attribute__((noinline))
#else
#define G23_NOINLINE
#endif

G23_NOINLINE void* operator new(std::size_t size) {
    if (alloc_tracker::enabled) {
        ++alloc_tracker::count;
    }
    if (void* ptr = std::malloc(size == 0 ? 1 : size)) {
        return ptr;
    }
    throw std::bad_alloc{};
}

G23_NOINLINE void operator delete(void* ptr) noexcept {
    std::free(ptr);
}

G23_NOINLINE void operator delete(void* ptr, std::size_t) noexcept {
    std::free(ptr);
}

// ============================================================================
// SECTION 1: Introduction to std::function
// ============================================================================
// std::function<R(Args...)> is a value-based, type-erased wrapper that can
// hold ANY copyable callable matching the signature R(Args...):
//   - free functions
//   - function objects (functors)
//   - stateless and stateful lambdas
//   - member functions (typically via lambdas)
namespace sec1_intro {

void freeFunction(int x) {
    std::cout << "  [Free function] received: " << x << "\n";
}

struct Functor {
    int factor = 2;
    void operator()(int x) const {
        std::cout << "  [Functor]       " << x << " * " << factor
                  << " = " << (x * factor) << "\n";
    }
};

void run() {
    std::cout << "=== SECTION 1: Introduction to std::function ===\n";

    // A default-constructed std::function is empty
    std::function<void(int)> fn;
    std::cout << "  Empty initially? " << std::boolalpha << !fn << "\n";

    // Invoking an empty std::function throws std::bad_function_call
    try {
        fn(42);
    } catch (std::bad_function_call const& e) {
        std::cout << "  Caught expected exception on empty call: " << e.what() << "\n";
    }

    // 1. Free function
    fn = freeFunction;
    fn(10);

    // 2. Function object (functor)
    fn = Functor{3};
    fn(10);

    // 3. Lambda (with captured state)
    int offset = 5;
    fn = [offset](int x) {
        std::cout << "  [Lambda]        " << x << " + " << offset
                  << " = " << (x + offset) << "\n";
    };
    fn(10);

    std::cout << "\n";
}

} // namespace sec1_intro

// ============================================================================
// SECTION 2: Refactoring the Drawing of Shapes (Value-Based Strategy)
// ============================================================================
// Classic GoF Strategy required:
//   - Abstract base classes (DrawCircleStrategy, DrawSquareStrategy)
//   - Inheritance for every concrete strategy
//   - std::unique_ptr<DrawStrategy> inside Circle/Square (always heap-allocated,
//     pointer semantics, non-copyable by default unless you write clone())
//
// Value-Based Strategy replaces the base class and unique_ptr with
// std::function stored directly BY VALUE.
namespace sec2_strategy {

class Shape {
public:
    virtual ~Shape() = default;
    virtual void draw() const = 0;
};

class Circle : public Shape {
public:
    // The Strategy is now just a type alias for std::function.
    // No abstract DrawCircleStrategy base class is needed!
    using DrawStrategy = std::function<void(Circle const&)>;

    // Pass-by-value + std::move idiom (detailed in Section 3)
    explicit Circle(double radius, DrawStrategy drawer)
        : radius_{radius}
        , drawer_{std::move(drawer)}
    {
        if (!drawer_) {
            throw std::invalid_argument("Circle requires a valid DrawStrategy");
        }
    }

    // Because drawer_ is held by value, Circle is naturally COPYABLE with
    // independent value semantics — no custom clone() method needed!
    Circle(Circle const&) = default;
    Circle& operator=(Circle const&) = default;
    Circle(Circle&&) noexcept = default;
    Circle& operator=(Circle&&) noexcept = default;

    double radius() const noexcept { return radius_; }

    void draw() const override {
        drawer_(*this);
    }

    // Strategies can also be replaced cleanly at runtime
    void setDrawStrategy(DrawStrategy drawer) {
        if (!drawer) {
            throw std::invalid_argument("DrawStrategy cannot be empty");
        }
        drawer_ = std::move(drawer);
    }

private:
    double radius_;
    DrawStrategy drawer_;
};

class Square : public Shape {
public:
    using DrawStrategy = std::function<void(Square const&)>;

    explicit Square(double side, DrawStrategy drawer)
        : side_{side}
        , drawer_{std::move(drawer)}
    {
        if (!drawer_) {
            throw std::invalid_argument("Square requires a valid DrawStrategy");
        }
    }

    double side() const noexcept { return side_; }

    void draw() const override {
        drawer_(*this);
    }

private:
    double side_;
    DrawStrategy drawer_;
};

// Concrete Strategy: completely independent! NO inheritance from any base class.
class OpenGLCircleStrategy {
public:
    explicit OpenGLCircleStrategy(std::string color = "blue")
        : color_{std::move(color)} {}

    void operator()(Circle const& c) const {
        std::cout << "  [OpenGL] Drawing " << color_
                  << " Circle with radius " << c.radius() << "\n";
    }

private:
    std::string color_;
};

class OpenGLSquareStrategy {
public:
    void operator()(Square const& s) const {
        std::cout << "  [OpenGL] Drawing Square with side " << s.side() << "\n";
    }
};

// Even a plain free function works as a strategy
void drawCircleASCII(Circle const& c) {
    std::cout << "  [ASCII]  (O) Circle r=" << c.radius() << "\n";
}

void run() {
    std::cout << "=== SECTION 2: Value-Based Strategy (Shapes) ===\n";

    std::vector<std::unique_ptr<Shape>> shapes;

    // 1. Concrete functor strategy (no base class, no inheritance coupling)
    shapes.emplace_back(std::make_unique<Circle>(2.5, OpenGLCircleStrategy{"red"}));

    // 2. Square with its concrete strategy
    shapes.emplace_back(std::make_unique<Square>(4.0, OpenGLSquareStrategy{}));

    // 3. Inline lambda strategy — zero boilerplate!
    shapes.emplace_back(std::make_unique<Circle>(5.0, [](Circle const& c) {
        std::cout << "  [SVG]    <circle r=\"" << c.radius() << "\" />\n";
    }));

    // 4. Free function strategy
    shapes.emplace_back(std::make_unique<Circle>(1.0, drawCircleASCII));

    for (auto const& shape : shapes) {
        shape->draw();
    }

    // Value semantics benefit: copying a Circle produces a fully independent copy
    Circle original{3.0, OpenGLCircleStrategy{"green"}};
    Circle copy = original;
    copy.setDrawStrategy(drawCircleASCII); // Does NOT affect 'original'

    std::cout << "  Value semantics check (independent copies):\n";
    original.draw(); // Still OpenGL green
    copy.draw();     // Now ASCII

    std::cout << "\n";
}

} // namespace sec2_strategy

// ============================================================================
// SECTION 3: Why Pass std::function by Value + std::move?
// ============================================================================
// Demonstrates the exact trade-off discussed in Guideline 23:
//   - Taking `Action const&` forces a COPY even when given an rvalue/temporary,
//     because you cannot move from a const object (even with std::move).
//   - Providing both `const&` and `&&` overloads avoids the copy, but doubles
//     constructor boilerplate for Circle, Square, etc.
//   - Taking by value + std::move is an elegant compromise:
//       * rvalue -> 0 copies (just cheap std::function move(s))
//       * lvalue -> 1 copy + 1 cheap std::function move
namespace sec3_pass_by_value {

struct TrackedStrategy {
    static inline int copies = 0;
    static inline int moves = 0;

    static void reset() noexcept { copies = 0; moves = 0; }

    int id = 1;
    TrackedStrategy() = default;
    TrackedStrategy(TrackedStrategy const& other) : id(other.id) { ++copies; }
    TrackedStrategy(TrackedStrategy&& other) noexcept : id(other.id) { ++moves; }
    TrackedStrategy& operator=(TrackedStrategy const&) = default;
    TrackedStrategy& operator=(TrackedStrategy&&) noexcept = default;

    void operator()() const {}
};

// Approach A: Reference-to-const (TRAP: rvalues get unnecessarily copied!)
class ShapeConstRef {
public:
    using DrawStrategy = std::function<void()>;

    // Even writing `drawer_(std::move(drawer))` here STILL COPIES,
    // because moving from a `const` object silently falls back to copying.
    explicit ShapeConstRef(DrawStrategy const& drawer)
        : drawer_(drawer) {}

private:
    DrawStrategy drawer_;
};

// Approach B: Pass by value + std::move (Guideline 23's elegant compromise)
class ShapeByValue {
public:
    using DrawStrategy = std::function<void()>;

    explicit ShapeByValue(DrawStrategy drawer)
        : drawer_(std::move(drawer)) {}

private:
    DrawStrategy drawer_;
};

void run() {
    std::cout << "=== SECTION 3: Pass by Value vs Reference-to-Const ===\n";
    using DrawStrategy = std::function<void()>;

    // --- Case 1: Passing a temporary callable directly (like OpenGLCircleStrategy{}) ---
    {
        TrackedStrategy::reset();
        ShapeConstRef s(TrackedStrategy{}); // moves into temp std::function, then COPIES into member!
        std::cout << "  [const&]   with temporary callable -> payload copies: "
                  << TrackedStrategy::copies << ", payload moves: " << TrackedStrategy::moves
                  << " (unnecessary copy!)\n";
    }
    {
        TrackedStrategy::reset();
        ShapeByValue s(TrackedStrategy{});  // moves into param std::function, then cheap std::function move!
        std::cout << "  [by value] with temporary callable -> payload copies: "
                  << TrackedStrategy::copies << ", payload moves: " << TrackedStrategy::moves
                  << " (0 copies!)\n";
    }

    // --- Case 2: Passing an rvalue std::function ---
    {
        DrawStrategy temp{TrackedStrategy{}};
        TrackedStrategy::reset();
        ShapeConstRef s(std::move(temp)); // rvalue binds to const& -> COPIES payload!
        std::cout << "  [const&]   with rvalue std::function -> payload copies: "
                  << TrackedStrategy::copies << " (unnecessary copy!)\n";
    }
    {
        DrawStrategy temp{TrackedStrategy{}};
        TrackedStrategy::reset();
        ShapeByValue s(std::move(temp)); // std::function move transfers ownership -> 0 payload copies!
        std::cout << "  [by value] with rvalue std::function -> payload copies: "
                  << TrackedStrategy::copies << " (0 copies!)\n";
    }

    // --- Case 3: Passing an lvalue std::function ---
    {
        DrawStrategy named{TrackedStrategy{}};
        TrackedStrategy::reset();
        ShapeConstRef s(named);
        std::cout << "  [const&]   with lvalue std::function -> payload copies: "
                  << TrackedStrategy::copies << "\n";
    }
    {
        DrawStrategy named{TrackedStrategy{}};
        TrackedStrategy::reset();
        ShapeByValue s(named); // 1 copy into param + 1 cheap std::function move into member
        std::cout << "  [by value] with lvalue std::function -> payload copies: "
                  << TrackedStrategy::copies << " (+ 1 cheap std::function move)\n";
    }

    std::cout << "\n";
}

} // namespace sec3_pass_by_value

// ============================================================================
// SECTION 4: Performance — Small Buffer Optimization (SBO) vs Heap Allocation
//            and Compile-Time Policy-Based Design
// ============================================================================
// Classic OOP Strategy (std::unique_ptr) ALWAYS allocates on the heap.
// std::function uses Small Buffer Optimization (SBO): small callables fit
// directly inside the std::function object with ZERO heap allocations!
// Only callables larger than the SBO buffer fall back to heap allocation.
namespace sec4_performance {

struct ClassicBase {
    virtual ~ClassicBase() = default;
    virtual int execute(int x) const = 0;
};

struct ClassicDouble : ClassicBase {
    int execute(int x) const override { return x * 2; }
};

// Compile-time alternative: Policy-Based Design (zero indirect call overhead,
// fully inlinable, but the strategy is fixed at compile time).
template <typename DrawPolicy>
class StaticCircle {
public:
    explicit StaticCircle(double r, DrawPolicy drawer = DrawPolicy{})
        : radius_{r}, drawer_{std::move(drawer)} {}

    void draw() const { drawer_(radius_); }

private:
    double radius_;
    DrawPolicy drawer_;
};

void run() {
    std::cout << "=== SECTION 4: Performance (SBO vs Heap & Policy-Based) ===\n";

    // 1. Classic OOP Strategy with std::unique_ptr -> always heap-allocates
    alloc_tracker::reset();
    alloc_tracker::enabled = true;
    {
        std::unique_ptr<ClassicBase> ptr = std::make_unique<ClassicDouble>();
        (void)ptr->execute(21);
    }
    alloc_tracker::enabled = false;
    std::cout << "  Classic unique_ptr<Strategy> heap allocations: "
              << alloc_tracker::count << "\n";

    // 2. std::function with a SMALL callable -> fits inside SBO (0 heap allocs)
    alloc_tracker::reset();
    alloc_tracker::enabled = true;
    {
        int factor = 2;
        std::function<int(int)> smallFn = [factor](int x) { return x * factor; };
        (void)smallFn(21);
    }
    alloc_tracker::enabled = false;
    std::cout << "  std::function (small lambda) heap allocations: "
              << alloc_tracker::count << " (SBO!)\n";

    // 3. std::function with a LARGE callable -> exceeds SBO -> heap allocation
    alloc_tracker::reset();
    alloc_tracker::enabled = true;
    {
        std::array<double, 16> bigState{}; // 128 bytes — exceeds typical SBO size
        bigState[0] = 2.0;
        std::function<int(int)> largeFn = [bigState](int x) {
            return static_cast<int>(x * bigState[0]);
        };
        (void)largeFn(21);
    }
    alloc_tracker::enabled = false;
    std::cout << "  std::function (128B lambda)  heap allocations: "
              << alloc_tracker::count << " (exceeded SBO -> heap)\n";

    // 4. Policy-Based Design (when runtime swapping is not needed)
    auto fastDrawer = [](double r) {
        std::cout << "  [Policy-Based] Zero-overhead static draw, r=" << r << "\n";
    };
    StaticCircle<decltype(fastDrawer)> sc{7.5, fastDrawer};
    sc.draw();

    std::cout << "\n";
}

} // namespace sec4_performance

// ============================================================================
// SECTION 5: Value-Based Command Pattern
// ============================================================================
// Like Strategy, Command isolates *what* operation is performed.
// For single-operation commands (execute only), std::function eliminates
// the Command base class and pointer management entirely.
namespace sec5_command {

class Calculator {
public:
    using Command = std::function<int(int)>;

    void compute(Command cmd) {
        if (!cmd) {
            throw std::invalid_argument("Command cannot be empty");
        }
        current_ = cmd(current_);
        history_.push_back(std::move(cmd)); // Stored cleanly by value
    }

    int result() const noexcept { return current_; }

    // Replay the value-stored command history on any starting value
    int replayFrom(int initial) const {
        int val = initial;
        for (auto const& cmd : history_) {
            val = cmd(val);
        }
        return val;
    }

private:
    int current_ = 0;
    std::vector<Command> history_;
};

// Reusable command functors — no CalculatorCommand base class needed
struct Add {
    int operand;
    int operator()(int v) const { return v + operand; }
};

struct Multiply {
    int operand;
    int operator()(int v) const { return v * operand; }
};

void run() {
    std::cout << "=== SECTION 5: Value-Based Command Pattern ===\n";

    Calculator calc;
    calc.compute(Add{10});                        // 0 + 10 = 10
    calc.compute(Multiply{3});                    // 10 * 3 = 30
    calc.compute([](int v) { return v - 5; });    // 30 - 5 = 25 (inline lambda command)

    std::cout << "  Result after commands: " << calc.result() << "\n";
    std::cout << "  Replayed starting from 100: " << calc.replayFrom(100)
              << "  (((100 + 10) * 3) - 5)\n\n";
}

} // namespace sec5_command

// ============================================================================
// SECTION 6: Analyzing the Shortcomings of std::function
// ============================================================================
// Klaus Iglberger highlights key limitations to watch out for:
//   1. Broken const-correctness: std::function::operator() is always const,
//      so a `const std::function` can still mutate a `mutable` lambda!
//      (Fixed in C++23 with std::move_only_function<void() const>.)
//   2. Copyability requirement: std::function requires CopyConstructible
//      callables, rejecting move-only lambdas capturing std::unique_ptr.
//      (Fixed in C++23 with std::move_only_function.)
//   3. Single-operation interface: only wraps operator(). Cannot directly
//      express multi-method Strategies (draw + serialize) or Undoable Commands
//      (execute + undo) — for those, consider classic OOP or custom Type Erasure.
//   4. Runtime indirection + possible heap allocation if larger than SBO
//      (demonstrated in Section 4).
namespace sec6_shortcomings {

void run() {
    std::cout << "=== SECTION 6: Shortcomings of std::function ===\n";

    // --- Shortcoming 1: Missing const-correctness propagation ---
    // Even though `constFn` is `const`, invoking it mutates its captured state!
    int initial = 0;
    std::function<void()> const constFn = [counter = initial]() mutable {
        ++counter;
        std::cout << "  [const loophole] Called const std::function; internal counter = "
                  << counter << "\n";
    };
    constFn(); // Mutates internal state despite constFn being const!
    constFn(); // Mutates again!

    // --- Shortcoming 2: Copyability requirement (move-only callables rejected) ---
    // Uncommenting the lines below fails to compile because std::function
    // requires its stored target to be copy-constructible:
    //
    //   auto resource = std::make_unique<int>(99);
    //   std::function<void()> moveOnlyFn = [ptr = std::move(resource)]() {
    //       std::cout << *ptr << "\n";
    //   }; // COMPILE ERROR: lambda capturing unique_ptr is move-only!
    //
    // Fix in C++23: use std::move_only_function<void() const>.
    std::cout << "  [Move-only limit] std::function rejects lambdas capturing std::unique_ptr\n"
                 "                    (see commented example; C++23 adds std::move_only_function).\n";

    // --- Shortcoming 3: Single-operation interface ---
    // When a Command needs BOTH execute() and undo(), a single std::function
    // cannot represent both methods. For 2 simple ops, you can bundle a pair of
    // std::functions in a struct; for richer multi-operation interfaces, use
    // classic OOP or custom Type Erasure (Guideline 32).
    struct UndoableCommand {
        std::function<void()> execute;
        std::function<void()> undo;
    };

    int value = 10;
    UndoableCommand addFive{
        [&value]() { value += 5; },
        [&value]() { value -= 5; }
    };

    addFive.execute();
    std::cout << "  [Multi-op workaround] After execute: " << value;
    addFive.undo();
    std::cout << " -> After undo: " << value << "\n\n";
}

} // namespace sec6_shortcomings

// ============================================================================
// Main Entry Point
// ============================================================================
int main() {
    sec1_intro::run();
    sec2_strategy::run();
    sec3_pass_by_value::run();
    sec4_performance::run();
    sec5_command::run();
    sec6_shortcomings::run();
    return 0;
}
