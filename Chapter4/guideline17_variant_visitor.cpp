// ============================================================================
// Guideline 17: Consider std::variant for Implementing Visitor
// Based on: "C++ Software Design" by Klaus Iglberger (O'Reilly, 2022)
//
// Compile with C++17 or newer:
//   g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 guideline17_variant_visitor.cpp -o guideline17_demo
//   ./guideline17_demo
// ============================================================================

#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

constexpr double PI = 3.14159265358979323846;

// ============================================================================
// 1. HIGH-LEVEL DOMAIN TYPES (Above the Upper Architectural Boundary)
// ============================================================================
// Key Guideline 17 points demonstrated here:
// - Completely standalone value types: NO base class (Shape), NO virtual
//   functions, NO intrusive accept(Visitor&) member function.
// - Zero dependencies on graphics libraries, serialization, or std::variant.
// - Expresses pure domain data ("what" a Circle/Square is, not "how" it is
//   drawn or stored).

struct Point {
    double x = 0.0;
    double y = 0.0;
};

class Circle {
public:
    explicit Circle(double radius, Point center = {0.0, 0.0})
        : radius_(radius), center_(center) {}

    double radius() const { return radius_; }
    Point  center() const { return center_; }
    void   translate(double dx, double dy) { center_.x += dx; center_.y += dy; }

private:
    double radius_;
    Point  center_;
};

class Square {
public:
    explicit Square(double side, Point center = {0.0, 0.0})
        : side_(side), center_(center) {}

    double side()   const { return side_; }
    Point  center() const { return center_; }
    void   translate(double dx, double dy) { center_.x += dx; center_.y += dy; }

private:
    double side_;
    Point  center_;
};

// -------------------- Upper Architectural Boundary --------------------------
// Dependencies point STRICTLY UPWARD: Shape depends on Circle and Square;
// Circle and Square have zero knowledge of Shape.

// ============================================================================
// 2. CLOSED-SET ABSTRACTION WITH std::variant
// ============================================================================
// Key Guideline 17 points demonstrated here:
// - Value-semantic closed set of types defined non-intrusively.
// - Automatically inverts dependencies without abstract base classes or
//   cyclic dependencies (unlike classic GoF Visitor in Guideline 16).
// - Trade-off: The set of types is CLOSED at compile time. Adding a new type
//   (e.g., Triangle) requires editing this alias and all concrete visitors.

using Shape  = std::variant<Circle, Square>;
using Shapes = std::vector<Shape>; // Contiguous value storage: no heap ptrs!

// -------------------- Lower Architectural Boundary --------------------------
// Dependencies point STRICTLY UPWARD: Low-level operations implicitly depend
// on the types listed in Shape, while Shape knows nothing about Draw, Area,
// Translate, etc. Adding new operations NEVER modifies Shape, Circle, or Square.

// ============================================================================
// 3. LOW-LEVEL OPERATIONS (Visitors as Plain Function Objects)
// ============================================================================

// 3a. Read-only visitor (e.g., rendering / I/O detail -> Low level)
class Draw {
public:
    void operator()(Circle const& c) const {
        std::cout << "  Drawing Circle (radius=" << c.radius()
                  << ", center=(" << c.center().x << ", " << c.center().y << "))\n";
    }

    void operator()(Square const& s) const {
        std::cout << "  Drawing Square (side=" << s.side()
                  << ", center=(" << s.center().x << ", " << s.center().y << "))\n";
    }
};

// 3b. Visitor returning a value directly
// Unlike classic OOP Visitor (where virtual void accept(Visitor&) forces
// awkward result-member workarounds), std::visit returns the result directly.
struct Area {
    double operator()(Circle const& c) const {
        return PI * c.radius() * c.radius();
    }

    double operator()(Square const& s) const {
        return s.side() * s.side();
    }
};

// 3c. Stateful, mutating visitor
// Demonstrates adding a brand-new operation without touching Circle, Square,
// or Shape (Open-Closed Principle for operations).
class Translate {
public:
    Translate(double dx, double dy) : dx_(dx), dy_(dy) {}

    void operator()(Circle& c) const { c.translate(dx_, dy_); }
    void operator()(Square& s) const { s.translate(dx_, dy_); }

private:
    double dx_;
    double dy_;
};

// 3d. Compile-time exhaustiveness check (illustrative, disabled so file compiles)
#if 0
struct IncompleteVisitor {
    void operator()(Circle const&) const {}
    // Missing: void operator()(Square const&) const {}
    // Passing IncompleteVisitor{} to std::visit triggers a COMPILE-TIME ERROR.
    // If you add `Triangle` to `Shape`, the compiler flags every visitor you
    // forgot to update instead of failing silently at runtime.
};
#endif

// // ============================================================================
// // 4. INLINE / AD-HOC VISITORS WITH THE OVERLOAD PATTERN (C++17)
// // ============================================================================
// // Useful for short, localized operations where writing a dedicated visitor
// // struct would feel like unnecessary boilerplate.

// template <typename... Ts>
// struct Overload : Ts... {
//     using Ts::operator()...;
// };

// // Class template argument deduction (CTAD) guide (required in C++17; optional in C++20)
// template <typename... Ts>
// Overload(Ts...) -> Overload<Ts...>;

// // ============================================================================
// // 5. MULTI-DISPATCH (Visiting Multiple Variants Simultaneously)
// // ============================================================================
// // Classic OOP Visitor handles single dispatch (1 object x 1 operation) and
// // gets very verbose for binary operations between two polymorphic objects.
// // std::visit supports multiple variants natively.

// struct DescribePair {
//     std::string operator()(Circle const&, Circle const&) const {
//         return "Circle <-> Circle (check distance < r1 + r2)";
//     }
//     std::string operator()(Square const&, Square const&) const {
//         return "Square <-> Square (axis-aligned bounding box check)";
//     }
//     std::string operator()(Circle const&, Square const&) const {
//         return "Circle <-> Square (closest-point-on-box check)";
//     }
//     std::string operator()(Square const&, Circle const&) const {
//         return "Square <-> Circle (closest-point-on-box check)";
//     }
// };

// // ============================================================================
// // 6. NON-INTRUSIVENESS WITH THIRD-PARTY / BUILT-IN TYPES
// // ============================================================================
// // Because std::variant requires no inheritance, you can visit built-in types
// // (int, double, std::string) or sealed third-party library classes unchanged.

// struct ThirdPartyLabel final {
//     std::string text;
// };

// using PrintableValue = std::variant<int, double, std::string, ThirdPartyLabel>;

// // ============================================================================
// // 7. LIMITATIONS & TRADE-OFFS DEMONSTRATION
// // ============================================================================
// // 7a. Memory footprint / Size overhead:
// // A std::variant is at least as large as its LARGEST alternative plus an
// // internal index and alignment padding. Mixing tiny and huge types wastes
// // memory and can hurt cache locality.

// struct TinyTag {
//     char id = 'T'; // 1 byte
// };

// struct HugeMesh {
//     double vertices[128] = {}; // 1024 bytes
// };

// using UnbalancedVariant = std::variant<TinyTag, HugeMesh>;

// // 7b. Exception-safety edge case: valueless_by_exception()
// // If an exception is thrown during emplacement/type-changing assignment after
// // the previous alternative has been destroyed, std::variant enters the rare
// // "valueless_by_exception" state. Calling std::visit on it throws
// // std::bad_variant_access.

// struct ThrowingType {
//     explicit ThrowingType(int) {
//         throw std::runtime_error("Constructor failed during emplace!");
//     }
//     // Non-noexcept move prevents std::variant from constructing a temporary
//     // first, forcing in-place construction after destroying the previous value.
//     ThrowingType(ThrowingType&&) noexcept(false) {}
// };

// // 7c. Other std::variant constraints (compile-time notes):
// // - Alternatives must be complete object types (no references, no void,
// //   no C-style arrays directly; use std::monostate for an "empty" state or
// //   std::reference_wrapper<T> for references).
// // - Heavy template instantiation can increase compile times compared to
// //   classic virtual dispatch.
// // - No dynamic/plugin extensibility of types at runtime.

// ============================================================================
// HELPER: Operating over a contiguous collection of Shapes
// ============================================================================
void drawAllShapes(Shapes const& shapes) {
    for (Shape const& shape : shapes) {
        std::visit(Draw{}, shape);
    }
}

// ============================================================================
// MAIN: Run all demonstrations
// ============================================================================
int main() {
    std::cout << std::fixed << std::setprecision(2);

    std::cout << "=== 1 & 2. Value Semantics, Contiguous Storage & Draw Visitor ===\n";
    // Unlike std::vector<std::unique_ptr<Shape>>, no heap allocation per shape!
    Shapes shapes;
    shapes.emplace_back(Circle{2.3, {1.0, 2.0}});
    shapes.emplace_back(Square{1.2, {0.0, 0.0}});
    shapes.emplace_back(Circle{4.1, {-1.0, 3.0}});

    drawAllShapes(shapes);

    std::cout << "\n=== 3a. Direct Return Values from std::visit (Area Visitor) ===\n";
    double totalArea = 0.0;
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        double const area = std::visit(Area{}, shapes[i]);
        std::cout << "  Shape[" << i << "] area = " << area << "\n";
        totalArea += area;
    }
    std::cout << "  Total area = " << totalArea << "\n";

    std::cout << "\n=== 3b. Adding a New Mutating Operation (Translate Visitor) ===\n";
    for (Shape& shape : shapes) {
        std::visit(Translate{10.0, -5.0}, shape);
    }
    drawAllShapes(shapes);

    // std::cout << "\n=== 4. Ad-hoc Inline Visitor via Overload Pattern (Lambdas) ===\n";
    // auto perimeterVisitor = Overload{
    //     [](Circle const& c) { return 2.0 * PI * c.radius(); },
    //     [](Square const& s) { return 4.0 * s.side(); }
    // };
    // for (std::size_t i = 0; i < shapes.size(); ++i) {
    //     std::cout << "  Shape[" << i << "] perimeter = "
    //               << std::visit(perimeterVisitor, shapes[i]) << "\n";
    // }

    // std::cout << "\n=== 5. Multi-Dispatch (Visiting Two Variants Simultaneously) ===\n";
    // std::cout << "  shapes[0] vs shapes[1]: "
    //           << std::visit(DescribePair{}, shapes[0], shapes[1]) << "\n";
    // std::cout << "  shapes[0] vs shapes[2]: "
    //           << std::visit(DescribePair{}, shapes[0], shapes[2]) << "\n";

    // std::cout << "\n=== 6. Non-Intrusiveness (Built-in & final Third-Party Types) ===\n";
    // std::vector<PrintableValue> values = {
    //     42,
    //     3.14,
    //     std::string{"value semantics"},
    //     ThirdPartyLabel{"sealed-class"}
    // };
    // auto printValue = Overload{
    //     [](int v)                    { std::cout << "  int: " << v << "\n"; },
    //     [](double v)                 { std::cout << "  double: " << v << "\n"; },
    //     [](std::string const& s)     { std::cout << "  string: \"" << s << "\"\n"; },
    //     [](ThirdPartyLabel const& l) { std::cout << "  ThirdPartyLabel: [" << l.text << "]\n"; }
    // };
    // for (auto const& val : values) {
    //     std::visit(printValue, val);
    // }

    // std::cout << "\n=== 7a. Trade-Off: Memory Size Overhead of std::variant ===\n";
    // std::cout << "  sizeof(Circle) = " << sizeof(Circle) << " bytes\n";
    // std::cout << "  sizeof(Square) = " << sizeof(Square) << " bytes\n";
    // std::cout << "  sizeof(Shape)  = " << sizeof(Shape)
    //           << " bytes (well-balanced: largest alternative + index/padding)\n";
    // std::cout << "  sizeof(TinyTag)           = " << sizeof(TinyTag) << " byte\n";
    // std::cout << "  sizeof(HugeMesh)          = " << sizeof(HugeMesh) << " bytes\n";
    // std::cout << "  sizeof(UnbalancedVariant) = " << sizeof(UnbalancedVariant)
    //           << " bytes (every TinyTag pays the HugeMesh footprint!)\n";

    // std::cout << "\n=== 7b. Edge Case: valueless_by_exception() ===\n";
    // std::variant<int, ThrowingType> risky = 10;
    // try {
    //     // Destroys the held int, then throws while constructing ThrowingType,
    //     // leaving `risky` in the valueless_by_exception state.
    //     risky.emplace<ThrowingType>(42);
    // } catch (std::runtime_error const& e) {
    //     std::cout << "  Caught exception during emplace: " << e.what() << "\n";
    // }
    // std::cout << "  risky.valueless_by_exception() = "
    //           << std::boolalpha << risky.valueless_by_exception() << "\n";

    // try {
    //     std::visit([](auto const&) {}, risky);
    // } catch (std::bad_variant_access const& e) {
    //     std::cout << "  std::visit on valueless variant threw: " << e.what() << "\n";
    // }

    return 0;
}
