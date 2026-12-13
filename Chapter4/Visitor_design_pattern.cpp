// ============================================================================
// Study Guide: The Visitor Design Pattern (Modern C++ std::variant Approach)
// ============================================================================
//
// WHAT IS THE VISITOR DESIGN PATTERN?
//   The Visitor pattern separates *operations* (algorithms like Draw, Area,
//   Serialize) from the *data types* they operate on (Circle, Square).
//   Instead of putting `draw()` inside Circle and Square, each operation lives
//   in its own external class (a "Visitor").
//
// WHY USE IT? (Open-Closed Principle for Operations)
//   - Adding a NEW OPERATION (e.g., Area, Rotate, ExportToSVG) requires ZERO
//     changes to Circle, Square, or Shape. Just write a new visitor class!
//   - Keeps domain types (Circle, Square) clean and free of low-level
//     dependencies (like graphics or serialization libraries).
//
// THE CORE TRADE-OFF:
//   - EASY  -> Adding new operations (just add a new Visitor class).
//   - HARD  -> Adding new types (the set of types is CLOSED; adding Triangle
//              means updating `Shape` and every Visitor — though the compiler
//              will tell you every place you missed!).
//   (Contrast with classic OOP virtual functions, which make adding new types
//    easy and adding new operations hard.)
//
// MODERN C++ (std::variant) vs. CLASSIC GoF OOP VISITOR:
//   Classic GoF Visitor needs: an abstract base `Shape`, an abstract base
//   `ShapeVisitor`, an intrusive `virtual void accept(ShapeVisitor&)` in every
//   shape, double dispatch, heap allocations (`unique_ptr<Shape>`), and has a
//   cyclic dependency between Shape and ShapeVisitor.
//
//   Modern C++ Visitor (shown here) replaces all of that with:
//     1. Plain, unrelated value classes (Circle, Square) — no inheritance!
//     2. `std::variant<Circle, Square>` as the closed set of types.
//     3. Plain function objects with overloaded `operator()` as Visitors.
//     4. `std::visit(visitor, variant)` for type-safe dispatch.
//
// Compile with C++17 or newer:
//   g++ -std=c++17 -Wall -Wextra Visitor_design_pattern.cpp -o visitor_demo
// ============================================================================

#include <iostream>
#include <string>
#include <variant>  // Provides std::variant (closed type set) and std::visit (dispatcher)
#include <vector>

constexpr double PI = 3.14159265358979323846;

// Simple 2D coordinate value type shared by the geometric shapes.
struct Point {
    double x = 0.0;
    double y = 0.0;
};

// ============================================================================
// 1. CONCRETE ELEMENTS (The Visitable Data Types)
// ============================================================================
// Notice what is INTENTIONALLY MISSING from Circle and Square:
//   - NO base class (no `class Circle : public Shape`).
//   - NO `virtual` functions and NO vtable overhead.
//   - NO intrusive `accept(Visitor&)` member function.
//   - NO `draw()` method (keeps rendering details out of geometric data).
//
// Trade-off (Encapsulation):
//   Because operations like `Draw` live *outside* these classes, Circle and
//   Square must expose public getters (`radius()`, `side()`, `center()`) so
//   external visitors can inspect their data.

class Circle {
public:
    // `explicit` prevents accidental implicit conversion from a raw double to Circle.
    explicit Circle(double radius, Point center = {0.0, 0.0})
        : radius_(radius), center_(center) {}

    // Accessors used by external visitors (e.g., Draw, Area, Serialize).
    double radius() const { return radius_; }
    Point  center() const { return center_; }

    // Mutator that could be invoked by a non-const mutating visitor (e.g., Translate).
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

// ============================================================================
// 2. CONCRETE VISITOR (An External Operation)
// ============================================================================
// In the std::variant Visitor pattern, a Visitor is simply a callable object
// (functor) that provides one `operator()` overload for EACH type in the variant.
//
// Key advantages over classic OOP `ShapeVisitor`:
//   - No base class (`ShapeVisitor`) and no `virtual`/`override` boilerplate.
//   - Compile-time exhaustiveness check: if you omit an overload (e.g., forget
//     `Square`, or later add `Triangle` to `Shape`), `std::visit` produces a
//     compile-time error instead of silently failing at runtime.
//   - Can return values directly (e.g., `double operator()(const Circle&) const`
//     for an `Area` visitor), whereas classic OOP `accept()` returns `void`.
//   - Read-only vs. Mutating is controlled naturally by parameter constness:
//     here `const Circle&` means Draw only reads; `Circle&` would allow mutation.

class Draw{
public:
    // Trailing `const` promises that calling `Draw{}` does not modify Draw itself.
    void operator()(const Circle&) const;
    void operator()(const Square&) const;
};

// Defining the `operator()` bodies out-of-line shows how, in a real project,
// the rendering implementation (e.g., OpenGL/SVG calls) can live in a separate
// .cpp file without Circle or Square ever knowing about graphics libraries.
void Draw::operator()(const Circle& c) const {
    std::cout << "Circle, radius=" << c.radius() << '\n';
}

void Draw::operator()(const Square& s) const {
    std::cout << "Square, side=" << s.side() << '\n';
}

// ============================================================================
// 3. THE CLOSED TYPE SET (`std::variant`)
// ============================================================================
// `Shape` is a type-safe tagged union that holds EITHER a `Circle` OR a `Square`
// directly by value (no pointers, no heap allocation).
//
// Dependency Direction (No Cyclic Dependency!):
//   - `Shape` knows about `Circle` and `Square`.
//   - `Circle` and `Square` know NOTHING about `Shape` or `Draw`.
//   - `Shape` knows NOTHING about `Draw` (or any future visitor).
//
// Memory note:
//   `sizeof(Shape)` is roughly `max(sizeof(Circle), sizeof(Square))` plus a
//   small tag/index tracking which alternative is currently active.
using Shape = std::variant<Circle, Square>;

// ============================================================================
// 4. VISITING / DISPATCH (`std::visit`)
// ============================================================================
// Iterates over a collection of heterogeneous shapes and applies the `Draw`
// visitor to each one.
void drawAllShapes(const std::vector<Shape>& shapes){
    for(const auto& s : shapes){
        // `std::visit` replaces classic OOP double dispatch (`s->accept(Draw{})`):
        //   1. Checks at runtime which type is currently active inside `s`.
        //   2. Calls the matching `Draw::operator()` overload directly
        //      (typically compiled into a fast jump table / switch).
        // `Draw{}` constructs a lightweight, stateless temporary visitor.
        std::visit(Draw{}, s);
    }
}


// ============================================================================
// 5. CLIENT CODE / USAGE
// ============================================================================
int main(){
    // Value-semantic polymorphic container:
    // Unlike classic OOP `std::vector<std::unique_ptr<Shape>>`, all Shape
    // objects live contiguously in memory with zero per-object heap allocations,
    // which is faster and more cache-friendly.
    std::vector<Shape> shapes;

    // `emplace_back` constructs each `Shape` variant in-place in the vector:
    shapes.emplace_back(Circle{2.0});  // Active alternative: Circle
    shapes.emplace_back(Square{1.5});  // Active alternative: Square
    shapes.emplace_back(Circle{4.2});  // Active alternative: Circle

    // Dispatches `Draw` to each shape based on its active variant type.
    drawAllShapes(shapes);

    // STUDY EXERCISES TO TRY NEXT:
    //   1. Add a new OPERATION (easy!): Write a `struct Area` with
    //      `double operator()(const Circle&) const` and
    //      `double operator()(const Square&) const`, then capture its return
    //      value directly via `double a = std::visit(Area{}, s);`.
    //   2. Add a MUTATING operation: Write a `Translate` visitor storing (dx, dy)
    //      whose `operator()` takes non-const `Circle&` and `Square&`.
    //   3. Add a new TYPE (see the trade-off!): Create `class Triangle`, add it
    //      to `using Shape = std::variant<Circle, Square, Triangle>;`, and
    //      observe how the compiler immediately flags `Draw` as incomplete.
    return 0;
}
