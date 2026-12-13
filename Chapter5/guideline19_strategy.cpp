// =============================================================================
// C++ Software Design (Klaus Iglberger)
// Guideline 19: Use Strategy to Isolate How Things Are Done
//
// Self-contained, compilable C++20 demonstration covering every section of
// Guideline 19:
//   1. Analyzing the Design Issues (tight coupling & inheritance explosion)
//   2. Analyzing the Shortcomings of the Naive Strategy (monolithic interface)
//   3. The Strategy Design Pattern Explained (isolated DrawStrategy<T> + DI)
//   4. Comparison Between Visitor and Strategy (orthogonal extensibility axes)
//   5. Analyzing the Shortcomings of Strategy (pointer/allocation/ctor bloat)
//   6. Policy-Based Design (compile-time Strategy, zero overhead, trade-offs)
//
// Compile with:
//   g++ -std=c++20 -Wall -Wextra -Wpedantic guideline19_strategy.cpp -o guideline19
// =============================================================================

#include <cassert>
#include <concepts>
#include <iostream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

struct Point {
    double x{0.0};
    double y{0.0};
};

// =============================================================================
// SECTION 1: Analyzing the Design Issues
// =============================================================================
// Problem A: Hardcoding *how* an operation is done (e.g., OpenGL rendering)
// directly inside domain classes violates the Single Responsibility Principle
// (SRP) and couples geometry data to a specific third-party graphics library.
//
// Problem B: Trying to vary the implementation via inheritance causes a
// combinatorial explosion of subclasses when you add graphics backends AND
// other varying dimensions (e.g., serialization formats).
namespace sec1_design_issues {

class Shape {
public:
    virtual ~Shape() = default;
    virtual void draw() const = 0;
};

// Problem A: Circle is tightly coupled to OpenGL. Switching to Vulkan or Metal
// forces modifying Circle directly (violates Open-Closed Principle).
class TightlyCoupledCircle : public Shape {
public:
    explicit TightlyCoupledCircle(double r) : radius_(r) {}
    void draw() const override {
        std::cout << "  [Coupled] Calling OpenGL directly for Circle(r="
                  << radius_ << ")\n";
    }

private:
    double radius_;
};

// Problem B: Solving variation with inheritance explodes multiplicatively:
//   M shapes x N renderers x K serializers = M * N * K classes!
class BaseCircle : public Shape {
public:
    explicit BaseCircle(double r) : radius_(r) {}
    double radius() const noexcept { return radius_; }

private:
    double radius_;
};

class OpenGLCircle : public BaseCircle {
public:
    using BaseCircle::BaseCircle;
    void draw() const override {
        std::cout << "  [Inheritance] OpenGLCircle(r=" << radius() << ")\n";
    }
};

class VulkanCircle : public BaseCircle {
public:
    using BaseCircle::BaseCircle;
    void draw() const override {
        std::cout << "  [Inheritance] VulkanCircle(r=" << radius() << ")\n";
    }
};

// Now imagine also needing JSON vs. Binary serialization:
//   OpenGLJsonCircle, OpenGLBinaryCircle, VulkanJsonCircle, VulkanBinaryCircle...
// Plus the same explosion for Square, Triangle, etc.!
class OpenGLJsonCircle : public OpenGLCircle {
public:
    using OpenGLCircle::OpenGLCircle;
    void serialize() const {
        std::cout << "  [Inheritance Explosion] OpenGLJsonCircle -> {\"r\": "
                  << radius() << "}\n";
    }
};

void run() {
    std::cout << "=== 1. Analyzing the Design Issues ===\n";
    TightlyCoupledCircle c1{2.0};
    c1.draw();

    VulkanCircle c2{3.5};
    c2.draw();

    OpenGLJsonCircle c3{4.0};
    c3.draw();
    c3.serialize();
    std::cout << "\n";
}

}  // namespace sec1_design_issues

// =============================================================================
// SECTION 2: Analyzing the Shortcomings of the Naive Strategy Solution
// =============================================================================
// A common mistake when introducing Strategy is putting overloaded draw()
// functions for *every* shape into a single monolithic DrawStrategy interface.
//
// Why this fails:
//  - Violates the Interface Segregation Principle (ISP): Circle depends on
//    Square (and every future shape) through the shared DrawStrategy header.
//  - Violates the Open-Closed Principle (OCP) for adding new types: adding a
//    Triangle forces editing DrawStrategy and ALL concrete strategies, causing
//    recompilation of Circle and Square.
namespace sec2_naive_strategy {

class Circle;
class Square;

// ANTI-PATTERN: Monolithic ("fat") Strategy interface
class NaiveDrawStrategy {
public:
    virtual ~NaiveDrawStrategy() = default;
    virtual void draw(Circle const& circle) const = 0;
    virtual void draw(Square const& square) const = 0;
    // Adding `Triangle` forces editing THIS class and every subclass!
};

class Shape {
public:
    virtual ~Shape() = default;
    virtual void draw() const = 0;
};

class Circle : public Shape {
public:
    Circle(double r, std::unique_ptr<NaiveDrawStrategy> drawer)
        : radius_(r), drawer_(std::move(drawer)) {
        if (!drawer_) throw std::invalid_argument("drawer cannot be null");
    }
    double radius() const noexcept { return radius_; }
    void draw() const override { drawer_->draw(*this); }

private:
    double radius_;
    std::unique_ptr<NaiveDrawStrategy> drawer_;
};

class Square : public Shape {
public:
    Square(double s, std::unique_ptr<NaiveDrawStrategy> drawer)
        : side_(s), drawer_(std::move(drawer)) {
        if (!drawer_) throw std::invalid_argument("drawer cannot be null");
    }
    double side() const noexcept { return side_; }
    void draw() const override { drawer_->draw(*this); }

private:
    double side_;
    std::unique_ptr<NaiveDrawStrategy> drawer_;
};

class OpenGLNaiveStrategy : public NaiveDrawStrategy {
public:
    void draw(Circle const& c) const override {
        std::cout << "  [Naive Strategy] OpenGL Circle(r=" << c.radius() << ")\n";
    }
    void draw(Square const& s) const override {
        std::cout << "  [Naive Strategy] OpenGL Square(s=" << s.side() << ")\n";
    }
};

void run() {
    std::cout << "=== 2. Shortcomings of the Naive (Monolithic) Strategy ===\n";
    Circle c{2.5, std::make_unique<OpenGLNaiveStrategy>()};
    Square s{4.0, std::make_unique<OpenGLNaiveStrategy>()};
    c.draw();
    s.draw();
    std::cout << "  Note: Adding Triangle here would break ISP/OCP by modifying NaiveDrawStrategy.\n\n";
}

}  // namespace sec2_naive_strategy

// =============================================================================
// SECTION 3: The Strategy Design Pattern Explained (Clean, Isolated Design)
// =============================================================================
// Fix the naive design by giving each type its own isolated strategy interface
// (either dedicated classes like DrawCircleStrategy / DrawSquareStrategy, or a
// class template DrawStrategy<T> to avoid boilerplate while keeping distinct
// interfaces per type).
//
// Key principles demonstrated:
//  - Dependency Inversion Principle (DIP): Circle owns its abstraction
//    (DrawStrategy<Circle>); high-level geometry never depends on OpenGL/Vulkan.
//  - Dependency Injection (DI): The concrete strategy is injected via the
//    constructor (composition over inheritance).
//  - Easy to add new implementations (OpenGL, Vulkan, SVG) -> OCP satisfied.
//  - Easy to add new shape types (Triangle) without touching Circle or Square.
namespace sec3_classic_strategy {

class Shape {
public:
    virtual ~Shape() = default;
    virtual void draw() const = 0;
};

// Parameterized Strategy interface: DrawStrategy<Circle> and
// DrawStrategy<Square> are completely independent types (ISP satisfied).
template <typename T>
class DrawStrategy {
public:
    virtual ~DrawStrategy() = default;
    virtual void draw(T const& shape) const = 0;
};

// --- Domain classes: pure geometry + delegation to their isolated strategy ---

class Circle : public Shape {
public:
    Circle(double radius, std::unique_ptr<DrawStrategy<Circle>> drawer)
        : radius_(radius), drawer_(std::move(drawer)) {
        if (!drawer_) {
            throw std::invalid_argument("Circle requires a non-null DrawStrategy");
        }
    }

    double radius() const noexcept { return radius_; }
    Point center() const noexcept { return center_; }

    void draw() const override { drawer_->draw(*this); }

private:
    double radius_;
    Point center_{};
    std::unique_ptr<DrawStrategy<Circle>> drawer_;
};

class Square : public Shape {
public:
    Square(double side, std::unique_ptr<DrawStrategy<Square>> drawer)
        : side_(side), drawer_(std::move(drawer)) {
        if (!drawer_) {
            throw std::invalid_argument("Square requires a non-null DrawStrategy");
        }
    }

    double side() const noexcept { return side_; }
    Point center() const noexcept { return center_; }

    void draw() const override { drawer_->draw(*this); }

private:
    double side_;
    Point center_{};
    std::unique_ptr<DrawStrategy<Square>> drawer_;
};

// --- Concrete Strategies: isolated rendering details ---

class OpenGLCircleStrategy : public DrawStrategy<Circle> {
public:
    explicit OpenGLCircleStrategy(std::string color = "blue")
        : color_(std::move(color)) {}

    void draw(Circle const& c) const override {
        std::cout << "  [Strategy] OpenGL drawing " << color_
                  << " Circle(r=" << c.radius() << ")\n";
    }

private:
    std::string color_;
};

class VulkanCircleStrategy : public DrawStrategy<Circle> {
public:
    void draw(Circle const& c) const override {
        std::cout << "  [Strategy] Vulkan drawing Circle(r=" << c.radius() << ")\n";
    }
};

class OpenGLSquareStrategy : public DrawStrategy<Square> {
public:
    void draw(Square const& s) const override {
        std::cout << "  [Strategy] OpenGL drawing Square(s=" << s.side() << ")\n";
    }
};

// --- Adding a brand-new shape type requires ZERO edits to Circle or Square ---

class Triangle : public Shape {
public:
    Triangle(double base, double height,
             std::unique_ptr<DrawStrategy<Triangle>> drawer)
        : base_(base), height_(height), drawer_(std::move(drawer)) {
        if (!drawer_) {
            throw std::invalid_argument("Triangle requires a non-null DrawStrategy");
        }
    }

    double base() const noexcept { return base_; }
    double height() const noexcept { return height_; }
    void draw() const override { drawer_->draw(*this); }

private:
    double base_;
    double height_;
    std::unique_ptr<DrawStrategy<Triangle>> drawer_;
};

class SVGTriangleStrategy : public DrawStrategy<Triangle> {
public:
    void draw(Triangle const& t) const override {
        std::cout << "  [Strategy] SVG drawing Triangle(b=" << t.base()
                  << ", h=" << t.height() << ")\n";
    }
};

void drawAllShapes(std::vector<std::unique_ptr<Shape>> const& shapes) {
    for (auto const& shape : shapes) {
        shape->draw();
    }
}

void run() {
    std::cout << "=== 3. Clean Strategy Pattern (Isolated DrawStrategy<T>) ===\n";
    std::vector<std::unique_ptr<Shape>> shapes;
    shapes.emplace_back(std::make_unique<Circle>(
        2.0, std::make_unique<OpenGLCircleStrategy>("crimson")));
    shapes.emplace_back(std::make_unique<Circle>(
        3.5, std::make_unique<VulkanCircleStrategy>()));
    shapes.emplace_back(std::make_unique<Square>(
        5.0, std::make_unique<OpenGLSquareStrategy>()));
    shapes.emplace_back(std::make_unique<Triangle>(
        3.0, 4.0, std::make_unique<SVGTriangleStrategy>()));

    drawAllShapes(shapes);
    std::cout << "\n";
}

}  // namespace sec3_classic_strategy

// =============================================================================
// SECTION 4: Comparison Between Visitor and Strategy
// =============================================================================
// Visitor and Strategy solve orthogonal problems:
//   - Visitor:  Easy to add NEW OPERATIONS (Draw, Area, Serialize) to a closed
//               set of types; HARD to add new types (must update ShapeVisitor
//               and every concrete visitor).
//   - Strategy: Easy to add NEW TYPES (like Triangle in Section 3) and swap
//               HOW an existing operation runs; HARD to add a new operation
//               (must edit Shape base class and all derived shapes).
namespace sec4_visitor_vs_strategy {

class Circle;
class Square;

class ShapeVisitor {
public:
    virtual ~ShapeVisitor() = default;
    virtual void visit(Circle const&) const = 0;
    virtual void visit(Square const&) const = 0;
    // Adding a new shape type (Triangle) forces editing this interface!
};

class Shape {
public:
    virtual ~Shape() = default;
    virtual void accept(ShapeVisitor const& v) const = 0;
};

class Circle : public Shape {
public:
    explicit Circle(double r) : radius_(r) {}
    double radius() const noexcept { return radius_; }
    void accept(ShapeVisitor const& v) const override { v.visit(*this); }

private:
    double radius_;
};

class Square : public Shape {
public:
    explicit Square(double s) : side_(s) {}
    double side() const noexcept { return side_; }
    void accept(ShapeVisitor const& v) const override { v.visit(*this); }

private:
    double side_;
};

// Adding new operations with Visitor is effortless (no edits to Shape/Circle/Square):
class DrawVisitor : public ShapeVisitor {
public:
    void visit(Circle const& c) const override {
        std::cout << "  [Visitor: Draw] Circle(r=" << c.radius() << ")\n";
    }
    void visit(Square const& s) const override {
        std::cout << "  [Visitor: Draw] Square(s=" << s.side() << ")\n";
    }
};

class AreaVisitor : public ShapeVisitor {
public:
    void visit(Circle const& c) const override {
        std::cout << "  [Visitor: Area] Circle area = "
                  << (3.1415926535 * c.radius() * c.radius()) << "\n";
    }
    void visit(Square const& s) const override {
        std::cout << "  [Visitor: Area] Square area = "
                  << (s.side() * s.side()) << "\n";
    }
};

void run() {
    std::cout << "=== 4. Comparison: Visitor vs. Strategy ===\n";
    std::vector<std::unique_ptr<Shape>> shapes;
    shapes.emplace_back(std::make_unique<Circle>(2.0));
    shapes.emplace_back(std::make_unique<Square>(3.0));

    DrawVisitor drawer;
    AreaVisitor areaCalc;
    for (auto const& s : shapes) {
        s->accept(drawer);
        s->accept(areaCalc);
    }
    std::cout << "  Summary: Visitor optimizes adding new operations; "
                 "Strategy optimizes adding new types & swapping *how*.\n\n";
}

}  // namespace sec4_visitor_vs_strategy

// =============================================================================
// SECTION 5: Analyzing the Shortcomings of the Strategy Design Pattern
// =============================================================================
// Classic OOP Strategy has real costs when over-applied:
//   1. Member/Memory bloat: Extracting many operations (draw, serialize,
//      collide, ...) adds a pointer member per strategy to every object.
//   2. Constructor bloat: Callers must construct and inject N strategy objects.
//   3. Runtime overhead: Separate heap allocations + pointer chasing + virtual
//      dispatch inhibit CPU cache locality and compiler inlining.
//   4. Fixed operation set: Still hard to add a brand-new operation to Shape.
// (For decoupling an entire implementation or many cohesive operations, later
//  chapters introduce Bridge, External Polymorphism, and Type Erasure.)
namespace sec5_shortcomings {

class HeavyCircle;

struct DrawStrategy {
    virtual ~DrawStrategy() = default;
    virtual void draw(HeavyCircle const&) const = 0;
};
struct SerializeStrategy {
    virtual ~SerializeStrategy() = default;
    virtual std::string serialize(HeavyCircle const&) const = 0;
};
struct CollisionStrategy {
    virtual ~CollisionStrategy() = default;
    virtual bool hitTest(HeavyCircle const&, Point p) const = 0;
};

struct PlainCircleData {
    double radius;
    Point center;
};

// Every extracted operation adds another owning pointer, another heap
// allocation, another virtual call, and another constructor parameter.
class HeavyCircle {
public:
    HeavyCircle(double r,
                std::unique_ptr<DrawStrategy> drawer,
                std::unique_ptr<SerializeStrategy> serializer,
                std::unique_ptr<CollisionStrategy> collider)
        : radius_(r),
          drawer_(std::move(drawer)),
          serializer_(std::move(serializer)),
          collider_(std::move(collider)) {
        assert(drawer_ && serializer_ && collider_);
    }

    double radius() const noexcept { return radius_; }
    void draw() const { drawer_->draw(*this); }
    std::string serialize() const { return serializer_->serialize(*this); }
    bool hitTest(Point p) const { return collider_->hitTest(*this, p); }

private:
    double radius_;
    Point center_{};
    std::unique_ptr<DrawStrategy> drawer_;
    std::unique_ptr<SerializeStrategy> serializer_;
    std::unique_ptr<CollisionStrategy> collider_;
};

struct ConsoleDraw : DrawStrategy {
    void draw(HeavyCircle const& c) const override {
        std::cout << "  [HeavyCircle] draw(r=" << c.radius() << ")\n";
    }
};
struct JsonSerialize : SerializeStrategy {
    std::string serialize(HeavyCircle const& c) const override {
        return "{\"circle_r\": " + std::to_string(c.radius()) + "}";
    }
};
struct SimpleCollision : CollisionStrategy {
    bool hitTest(HeavyCircle const& c, Point p) const override {
        return (p.x * p.x + p.y * p.y) <= (c.radius() * c.radius());
    }
};

void run() {
    std::cout << "=== 5. Shortcomings of Classic OOP Strategy ===\n";
    HeavyCircle hc{
        5.0,
        std::make_unique<ConsoleDraw>(),
        std::make_unique<JsonSerialize>(),
        std::make_unique<SimpleCollision>()
    };
    hc.draw();
    std::cout << "  [HeavyCircle] serialize: " << hc.serialize()
              << ", hit(3,4)=" << std::boolalpha << hc.hitTest({3.0, 4.0}) << "\n";
    std::cout << "  sizeof(PlainCircleData) = " << sizeof(PlainCircleData) << " bytes\n";
    std::cout << "  sizeof(HeavyCircle)     = " << sizeof(HeavyCircle)
              << " bytes (+ 3 heap allocations & 3 virtual dispatches)\n\n";
}

}  // namespace sec5_shortcomings

// =============================================================================
// SECTION 6: Policy-Based Design (Compile-Time Strategy)
// =============================================================================
// When the strategy does NOT need to change at runtime, replace the polymorphic
// base pointer with a template parameter (Policy-Based Design).
//
// Benefits:
//   - Zero virtual-call overhead inside the strategy: fully inlineable.
//   - No heap allocation; stateless policies occupy 0 bytes with
//     [[no_unique_address]] (C++20).
//   - C++20 concepts make policy requirements explicit and clear.
//
// Trade-offs:
//   - Strategy choice is fixed at compile time.
//   - PolicyCircle<OpenGLPolicy> and PolicyCircle<VulkanPolicy> are DIFFERENT
//     C++ types (they still need a common base like Shape to live in the same
//     homogeneous container).
//   - Template definitions typically must be exposed in headers.
namespace sec6_policy_based_design {

class Shape {
public:
    virtual ~Shape() = default;
    virtual void draw() const = 0;
};

template <typename DrawCircleStrategy>
class PolicyCircle;

// C++20 concept expressing what a DrawCirclePolicy must support
template <typename Policy, typename CircleType>
concept DrawPolicyFor = requires(Policy const& p, CircleType const& c) {
    { p(c) } -> std::same_as<void>;
};

template <typename DrawCircleStrategy>
class PolicyCircle : public Shape {
public:
    explicit PolicyCircle(double radius, DrawCircleStrategy drawer = {})
        requires DrawPolicyFor<DrawCircleStrategy, PolicyCircle>
        : radius_(radius), drawer_(std::move(drawer)) {}

    double radius() const noexcept { return radius_; }
    Point center() const noexcept { return center_; }

    // Calls drawer_ directly (non-virtual!) -> compiler can inline completely.
    void draw() const override { drawer_(*this); }

private:
    double radius_;
    Point center_{};
    [[no_unique_address]] DrawCircleStrategy drawer_;
};

// Stateless compile-time policies (no base class needed!)
struct OpenGLCirclePolicy {
    template <typename CircleT>
    void operator()(CircleT const& c) const {
        std::cout << "  [Policy] OpenGL Circle(r=" << c.radius()
                  << ") -- inlineable, zero heap alloc\n";
    }
};

struct VulkanCirclePolicy {
    template <typename CircleT>
    void operator()(CircleT const& c) const {
        std::cout << "  [Policy] Vulkan Circle(r=" << c.radius()
                  << ") -- inlineable, zero heap alloc\n";
    }
};

// Stateful compile-time policy is equally supported
struct TaggedCirclePolicy {
    std::string tag;
    template <typename CircleT>
    void operator()(CircleT const& c) const {
        std::cout << "  [Policy] " << tag << " Circle(r=" << c.radius() << ")\n";
    }
};

// Note: Different policies produce distinct C++ types!
static_assert(!std::is_same_v<PolicyCircle<OpenGLCirclePolicy>,
                              PolicyCircle<VulkanCirclePolicy>>,
              "Policy instantiations with different strategies are distinct types");

void run() {
    std::cout << "=== 6. Policy-Based Design (Compile-Time Strategy) ===\n";

    // Because both inherit from Shape, they can still be stored polymorphically
    // via Shape, while the drawing strategy itself has zero virtual overhead.
    std::vector<std::unique_ptr<Shape>> shapes;
    shapes.emplace_back(std::make_unique<PolicyCircle<OpenGLCirclePolicy>>(2.0));
    shapes.emplace_back(std::make_unique<PolicyCircle<VulkanCirclePolicy>>(3.5));
    shapes.emplace_back(std::make_unique<PolicyCircle<TaggedCirclePolicy>>(
        4.0, TaggedCirclePolicy{"Metal-Renderer"}));

    for (auto const& s : shapes) {
        s->draw();
    }

    std::cout << "  sizeof(PolicyCircle<OpenGLCirclePolicy>) = "
              << sizeof(PolicyCircle<OpenGLCirclePolicy>)
              << " bytes (vptr + radius + center; stateless policy adds 0 bytes)\n";

    // Bonus: Policy-Based Design / Compile-Time Strategy in the C++ Standard Library
    // (e.g., std::accumulate, std::sort, std::unique_ptr<T, Deleter>, std::vector<T, Alloc>)
    std::vector<int> values{1, 2, 3, 4, 5};
    auto sum = std::accumulate(values.begin(), values.end(), 0,
                               [](int a, int b) { return a + b; });
    auto product = std::accumulate(values.begin(), values.end(), 1,
                                   [](int a, int b) { return a * b; });
    std::cout << "  [STL Strategy] std::accumulate with add=" << sum
              << ", multiply=" << product << "\n\n";
}

}  // namespace sec6_policy_based_design

// =============================================================================
// Main: Run all sections of Guideline 19 in order
// =============================================================================
int main() {
    sec1_design_issues::run();
    sec2_naive_strategy::run();
    sec3_classic_strategy::run();
    sec4_visitor_vs_strategy::run();
    sec5_shortcomings::run();
    sec6_policy_based_design::run();
    return 0;
}
