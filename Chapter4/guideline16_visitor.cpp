// ============================================================================
// C++ Software Design (Klaus Iglberger)
// Guideline 16: Use Visitor to Extend Operations
//
// Compile with:
//   g++ -std=c++20 -Wall -Wextra -Wpedantic guideline16_visitor.cpp -o guideline16_visitor
// ============================================================================

#include <cmath>
#include <iostream>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Shared Geometry Helper
// ============================================================================
struct Point {
    double x{0.0};
    double y{0.0};
};

// ============================================================================
// PART 1: The Problem with Extending Operations via Virtual Functions
// ============================================================================
// Demonstrates why adding operations directly to an OOP base class fails:
//   1. Closed to external extension (third-party users cannot edit Shape).
//   2. Pure virtual functions force every derived class to update immediately.
//   3. Default implementations are awkward for operations like serialize().
//   4. Throwing a default exception is a pure virtual in disguise or violates
//      the Liskov Substitution Principle (LSP).
//   5. Interface bloat & coupling (graphics, serialization, etc. mixed into Shape).
// ============================================================================
namespace part1_oop_problems {

class Shape {
public:
    virtual ~Shape() = default;

    // Pure virtual: every derived class MUST implement it.
    // Adding another pure virtual breaks all existing subclasses.
    virtual void draw() const = 0;

    // Regular virtual with a reasonable default: maybe a no-op makes sense
    // for some shapes (e.g., rotating a circle around its own center).
    virtual void rotate(double /*radians*/) {}

    // BAD IDEA: Regular virtual throwing an exception as a "default".
    // Either every subclass MUST override it (pure virtual in disguise, caught
    // only at runtime instead of compile time), OR subclasses skip it and
    // break substitutability (LSP violation).
    virtual void serialize() const {
        throw std::logic_error("serialize() not implemented for this Shape!");
    }
};

class Circle : public Shape {
public:
    explicit Circle(double r) : radius_(r) {}

    void draw() const override {
        std::cout << "  [OOP] Drawing Circle (r=" << radius_ << ")\n";
    }

    void serialize() const override {
        std::cout << "  [OOP] Serializing Circle { radius: " << radius_ << " }\n";
    }

private:
    double radius_;
};

// Imagine another team adds Triangle and forgets (or chooses not) to override
// serialize(). It compiles fine, but violates the behavioral contract of Shape.
class Triangle : public Shape {
public:
    explicit Triangle(double side) : side_(side) {}

    void draw() const override {
        std::cout << "  [OOP] Drawing Triangle (side=" << side_ << ")\n";
    }
    // serialize() is NOT overridden -> inherits the throwing default!

private:
    double side_;
};

void demonstrate() {
    std::cout << "=== PART 1: Problems with Virtual Functions ===\n";

    std::vector<std::unique_ptr<Shape>> shapes;
    shapes.push_back(std::make_unique<Circle>(5.0));
    shapes.push_back(std::make_unique<Triangle>(3.0));

    for (auto const& shape : shapes) {
        shape->draw();
        try {
            // Caller expects ANY Shape to be serializable (LSP contract).
            shape->serialize();
        } catch (std::logic_error const& ex) {
            std::cout << "  [LSP VIOLATION CAUGHT AT RUNTIME] " << ex.what() << "\n";
        }
    }
    std::cout << "\n";
}

} // namespace part1_oop_problems


// ============================================================================
// PART 2: The Classic GoF Visitor Pattern
// ============================================================================
// Demonstrates how Visitor solves operation extensibility:
//   - Shape has ONE stable entry point: accept(ShapeVisitor const&).
//   - Operations live outside Shape as subclasses of ShapeVisitor.
//   - Anyone (even external library users) can add new operations without
//     modifying Shape, Circle, or Square (Open-Closed Principle for operations).
//   - Double dispatch resolves both the concrete Shape and concrete Visitor.
//
// Also illustrates classic Visitor shortcomings:
//   - Cyclic dependency: ShapeVisitor knows Circle & Square; Circle & Square
//     depend on ShapeVisitor.
//   - Weakened encapsulation: Circle & Square must expose getters (radius(),
//     side(), center()) so external visitors can inspect them.
//   - Awkward return values: visit() returns void, so AreaCalculator must
//     accumulate results in a member variable.
//   - Rigid type hierarchy: Adding a new Shape (e.g., Triangle) forces editing
//     ShapeVisitor and EVERY concrete visitor.
// ============================================================================
namespace part2_classic_visitor {

// --- Library Code (Owned by Library Author) ---------------------------------

// Forward declarations needed by ShapeVisitor -> creates cyclic dependency.
class Circle;
class Square;

// Abstract Visitor: enumerates the CLOSED set of concrete shape types.
class ShapeVisitor {
public:
    virtual ~ShapeVisitor() = default;

    virtual void visit(Circle const&) const = 0;
    virtual void visit(Square const&) const = 0;
};

// Abstract Element (Shape): intrusively exposes a single accept() hook.
// No draw(), no serialize(), no external library dependencies in Shape!
class Shape {
public:
    virtual ~Shape() = default;

    // Single virtual function needed for all read-only operations.
    virtual void accept(ShapeVisitor const& v) const = 0;
};

class Circle : public Shape {
public:
    explicit Circle(double radius, Point center = {})
        : radius_(radius), center_(center) {}

    // Weakened encapsulation: must expose data so external visitors can work.
    double radius() const noexcept { return radius_; }
    Point  center() const noexcept { return center_; }

    void accept(ShapeVisitor const& v) const override {
        // Virtual Dispatch #1 brought us here (dynamic type is now Circle).
        // `*this` has exact static type `Circle const&`.
        // Calling v.visit(*this) performs Virtual Dispatch #2 to the concrete visitor.
        v.visit(*this);
    }

private:
    double radius_;
    Point  center_;
};

class Square : public Shape {
public:
    explicit Square(double side, Point center = {})
        : side_(side), center_(center) {}

    double side()   const noexcept { return side_; }
    Point  center() const noexcept { return center_; }

    void accept(ShapeVisitor const& v) const override {
        v.visit(*this);
    }

private:
    double side_;
    Point  center_;
};

// Standard library-provided operations:
class Draw : public ShapeVisitor {
public:
    void visit(Circle const& c) const override {
        std::cout << "  [Draw] Circle at (" << c.center().x << ", " << c.center().y
                  << ") with radius " << c.radius() << "\n";
    }

    void visit(Square const& s) const override {
        std::cout << "  [Draw] Square at (" << s.center().x << ", " << s.center().y
                  << ") with side " << s.side() << "\n";
    }
};

class Serialize : public ShapeVisitor {
public:
    void visit(Circle const& c) const override {
        std::cout << "  [Serialize] {\"type\":\"circle\",\"r\":" << c.radius() << "}\n";
    }

    void visit(Square const& s) const override {
        std::cout << "  [Serialize] {\"type\":\"square\",\"side\":" << s.side() << "}\n";
    }
};

// --- Client Code (Owned by External User — NO edits to Shape!) --------------

// 1. Open-Closed Principle for Operations:
//    An external user adds SVG export without touching Shape, Circle, or Square.
class ExportToSVG : public ShapeVisitor {
public:
    void visit(Circle const& c) const override {
        std::cout << "  [SVG] <circle cx=\"" << c.center().x
                  << "\" cy=\"" << c.center().y
                  << "\" r=\"" << c.radius() << "\" />\n";
    }

    void visit(Square const& s) const override {
        std::cout << "  [SVG] <rect x=\"" << s.center().x
                  << "\" y=\"" << s.center().y
                  << "\" width=\"" << s.side()
                  << "\" height=\"" << s.side() << "\" />\n";
    }
};

// 2. Shortcoming Demo — Awkward Return Values:
//    Because accept() and visit() return void, computing a value forces the
//    visitor to carry state (here via `mutable` because visit() is const).
class AreaCalculator : public ShapeVisitor {
public:
    void visit(Circle const& c) const override {
        double const area = std::numbers::pi * c.radius() * c.radius();
        last_area_ = area;
        total_area_ += area;
    }

    void visit(Square const& s) const override {
        double const area = s.side() * s.side();
        last_area_ = area;
        total_area_ += area;
    }

    double lastArea()  const noexcept { return last_area_; }
    double totalArea() const noexcept { return total_area_; }

private:
    mutable double last_area_{0.0};
    mutable double total_area_{0.0};
};

// Helper showing uniform polymorphic usage with Double Dispatch:
void applyOperation(std::vector<std::unique_ptr<Shape>> const& shapes,
                    ShapeVisitor const& operation) {
    for (auto const& shape : shapes) {
        // Dispatch #1: shape->accept(...) -> Circle::accept or Square::accept
        // Dispatch #2: v.visit(*this)     -> Draw::visit, Serialize::visit, etc.
        shape->accept(operation);
    }
}

void demonstrate() {
    std::cout << "=== PART 2: Classic GoF Visitor Pattern ===\n";

    std::vector<std::unique_ptr<Shape>> shapes;
    shapes.push_back(std::make_unique<Circle>(2.0, Point{1.0, 2.0}));
    shapes.push_back(std::make_unique<Square>(4.0, Point{3.0, 5.0}));

    std::cout << "-- Library operation: Draw\n";
    applyOperation(shapes, Draw{});

    std::cout << "-- Library operation: Serialize\n";
    applyOperation(shapes, Serialize{});

    std::cout << "-- User-added operation (no Shape modification): ExportToSVG\n";
    applyOperation(shapes, ExportToSVG{});

    std::cout << "-- Shortcoming (stateful return value): AreaCalculator\n";
    AreaCalculator calc;
    for (auto const& shape : shapes) {
        shape->accept(calc);
        std::cout << "  [AreaCalculator] Shape area = " << calc.lastArea() << "\n";
    }
    std::cout << "  [AreaCalculator] Total area = " << calc.totalArea() << "\n\n";
}

} // namespace part2_classic_visitor


// // ============================================================================
// // PART 3: Mutating Visitor (Non-Const Operations like Rotate / Scale)
// // ============================================================================
// // Guideline 16 notes that const visitors cannot modify shapes. If you need
// // mutating operations (e.g., scaling or translating shapes), you either need
// // a separate non-const visitor hierarchy or non-const accept() overloads.
// // ============================================================================
// namespace part3_mutating_visitor {

// class Circle;
// class Square;

// class MutableShapeVisitor {
// public:
//     virtual ~MutableShapeVisitor() = default;
//     virtual void visit(Circle&) const = 0;
//     virtual void visit(Square&) const = 0;
// };

// class Shape {
// public:
//     virtual ~Shape() = default;
//     virtual void accept(MutableShapeVisitor const& v) = 0;
// };

// class Circle : public Shape {
// public:
//     explicit Circle(double r) : radius_(r) {}
//     double radius() const noexcept { return radius_; }
//     void   scale(double factor) noexcept { radius_ *= factor; }

//     void accept(MutableShapeVisitor const& v) override { v.visit(*this); }

// private:
//     double radius_;
// };

// class Square : public Shape {
// public:
//     explicit Square(double s) : side_(s) {}
//     double side() const noexcept { return side_; }
//     void   scale(double factor) noexcept { side_ *= factor; }

//     void accept(MutableShapeVisitor const& v) override { v.visit(*this); }

// private:
//     double side_;
// };

// class Scale : public MutableShapeVisitor {
// public:
//     explicit Scale(double factor) : factor_(factor) {}

//     void visit(Circle& c) const override {
//         c.scale(factor_);
//         std::cout << "  [Scale x" << factor_ << "] Circle new radius = " << c.radius() << "\n";
//     }

//     void visit(Square& s) const override {
//         s.scale(factor_);
//         std::cout << "  [Scale x" << factor_ << "] Square new side   = " << s.side() << "\n";
//     }

// private:
//     double factor_;
// };

// void demonstrate() {
//     std::cout << "=== PART 3: Mutating Visitor (Non-Const Operations) ===\n";

//     std::vector<std::unique_ptr<Shape>> shapes;
//     shapes.push_back(std::make_unique<Circle>(3.0));
//     shapes.push_back(std::make_unique<Square>(5.0));

//     Scale doubleSize{2.0};
//     for (auto& shape : shapes) {
//         shape->accept(doubleSize);
//     }
//     std::cout << "\n";
// }

// } // namespace part3_mutating_visitor


// // ============================================================================
// // PART 4: Acyclic Visitor (Breaking the Cyclic Dependency Trade-Off)
// // ============================================================================
// // Discussed in Guideline 16 as a remedy to the classic Visitor's cyclic
// // dependency and rigid type set:
// //   - AbstractVisitor is an empty polymorphic base (degenerate base class).
// //   - Each concrete shape has its own Visitor<T> interface.
// //   - Adding a new Shape (e.g., Triangle) does NOT force changes to existing
// //     visitors or an overarching ShapeVisitor base class!
// //   - Trade-off: relies on dynamic_cast (RTTI runtime overhead), multiple
// //     inheritance in concrete visitors, and silently skips unsupported types
// //     if a visitor forgets to inherit from Visitor<NewShape>.
// // ============================================================================
// namespace part4_acyclic_visitor {

// // Degenerate base class: knows NOTHING about any concrete Shape!
// class AbstractVisitor {
// public:
//     virtual ~AbstractVisitor() = default;
// };

// // Per-type visitor interface template
// template <typename T>
// class Visitor {
// public:
//     virtual ~Visitor() = default;
//     virtual void visit(T const&) const = 0;
// };

// class Shape {
// public:
//     virtual ~Shape() = default;
//     virtual void accept(AbstractVisitor const& v) const = 0;
// };

// class Circle : public Shape {
// public:
//     explicit Circle(double r) : radius_(r) {}
//     double radius() const noexcept { return radius_; }

//     void accept(AbstractVisitor const& v) const override {
//         // Runtime cross-cast via RTTI: breaks the compile-time dependency cycle,
//         // at the cost of dynamic_cast overhead.
//         if (auto const* cv = dynamic_cast<Visitor<Circle> const*>(&v)) {
//             cv->visit(*this);
//         } else {
//             std::cout << "  [Acyclic] Visitor does not handle Circle (skipped)\n";
//         }
//     }

// private:
//     double radius_;
// };

// class Square : public Shape {
// public:
//     explicit Square(double s) : side_(s) {}
//     double side() const noexcept { return side_; }

//     void accept(AbstractVisitor const& v) const override {
//         if (auto const* sv = dynamic_cast<Visitor<Square> const*>(&v)) {
//             sv->visit(*this);
//         } else {
//             std::cout << "  [Acyclic] Visitor does not handle Square (skipped)\n";
//         }
//     }

// private:
//     double side_;
// };

// // A brand-new Shape added later WITHOUT touching AbstractVisitor or Draw!
// class Triangle : public Shape {
// public:
//     explicit Triangle(double side) : side_(side) {}
//     double side() const noexcept { return side_; }

//     void accept(AbstractVisitor const& v) const override {
//         if (auto const* tv = dynamic_cast<Visitor<Triangle> const*>(&v)) {
//             tv->visit(*this);
//         } else {
//             std::cout << "  [Acyclic] Visitor does not handle Triangle (skipped)\n";
//         }
//     }

// private:
//     double side_;
// };

// // Concrete visitor opts into ONLY the shapes it supports via multiple inheritance.
// class Draw : public AbstractVisitor
//            , public Visitor<Circle>
//            , public Visitor<Square> {
// public:
//     void visit(Circle const& c) const override {
//         std::cout << "  [Acyclic Draw] Circle (r=" << c.radius() << ")\n";
//     }

//     void visit(Square const& s) const override {
//         std::cout << "  [Acyclic Draw] Square (side=" << s.side() << ")\n";
//     }
// };

// void demonstrate() {
//     std::cout << "=== PART 4: Acyclic Visitor (Breaking Cyclic Dependencies) ===\n";

//     std::vector<std::unique_ptr<Shape>> shapes;
//     shapes.push_back(std::make_unique<Circle>(2.5));
//     shapes.push_back(std::make_unique<Square>(6.0));
//     shapes.push_back(std::make_unique<Triangle>(4.0)); // Added without editing Draw!

//     Draw drawOp;
//     for (auto const& shape : shapes) {
//         shape->accept(drawOp);
//     }
//     std::cout << "\n";
// }

// } // namespace part4_acyclic_visitor


// ============================================================================
// main()
// ============================================================================
int main() {
    part1_oop_problems::demonstrate();
    part2_classic_visitor::demonstrate();
    // part3_mutating_visitor::demonstrate();
    // part4_acyclic_visitor::demonstrate();
    return 0;
}
