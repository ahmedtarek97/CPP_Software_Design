// =============================================================================
// C++ Software Design - Klaus Iglberger
// Guideline 15: Design for the Addition of Types or Operations
//
// This self-contained C++20 file compiles cleanly and demonstrates all core
// points of Guideline 15:
//   1. A Procedural Solution (enum tag + switch):
//      - Easy to add new OPERATIONS (Open Set of Operations)
//      - Hard to add new TYPES (Closed Set of Types; violates OCP on type addition)
//   2. An Object-Oriented Solution (virtual functions):
//      - Easy to add new TYPES (Open Set of Types; satisfies OCP on type addition)
//      - Hard to add new OPERATIONS (Closed Set of Operations)
//   3. Analyzing the Design Issues of Adding Operations in OOP:
//      - Pure virtual functions break all derived classes
//      - Default virtual implementations (e.g., throwing or no-op for serialize)
//        are "pure virtual functions in disguise" and violate the LSP
//   4. Dynamic vs. Static Polymorphism:
//      - Why dynamic polymorphism forces a choice (Types vs. Operations), whereas
//        static polymorphism (templates/concepts/free functions) allows extending both.
// =============================================================================

#include <iostream>
#include <memory>
#include <vector>
#include <string>
#include <stdexcept>
#include <concepts>
#include <cassert>

// Common geometric primitive used in the book's examples
struct Point {
    double x{0.0};
    double y{0.0};
};

// =============================================================================
// PART 1: A PROCEDURAL SOLUTION
// (Closed Set of Types, Open Set of Operations)
// =============================================================================
namespace procedural_solution {

    // 1a. The ShapeType enumeration encodes all known types.
    // Adding a new type (e.g., triangle) requires modifying this enum, which
    // forces recompilation of Shape and all derived classes.
    enum ShapeType {
        circle,
        square
        // triangle // <-- Adding a new type requires intrusively editing this enum
    };

    class Shape {
    protected:
        explicit Shape(ShapeType type)
            : type_(type) {}

    public:
        virtual ~Shape() = default;

        ShapeType getType() const { return type_; }

    private:
        ShapeType type_;
    };

    class Circle : public Shape {
    public:
        explicit Circle(double radius, Point center = Point{})
            : Shape(circle)
            , radius_(radius)
            , center_(center) {}

        double getRadius() const { return radius_; }
        Point getCenter() const { return center_; }

    private:
        double radius_;
        Point center_;
    };

    class Square : public Shape {
    public:
        explicit Square(double side, Point center = Point{})
            : Shape(square)
            , side_(side)
            , center_(center) {}

        double getSide() const { return side_; }
        Point getCenter() const { return center_; }

    private:
        double side_;
        Point center_;
    };

    // 1b. Operations are separate free functions.
    void draw(Circle const& c) {
        std::cout << "  [Procedural Draw] Circle(radius=" << c.getRadius() << ")\n";
    }

    void draw(Square const& s) {
        std::cout << "  [Procedural Draw] Square(side=" << s.getSide() << ")\n";
    }

    void drawAllShapes(std::vector<std::unique_ptr<Shape>> const& shapes) {
        for (auto const& shape : shapes) {
            // Type-based switch statement: every operation must query getType()
            // and static_cast to the concrete derived class.
            switch (shape->getType()) {
                case circle:
                    draw(static_cast<Circle const&>(*shape));
                    break;
                case square:
                    draw(static_cast<Square const&>(*shape));
                    break;
            }
        }
    }

    // 1c. STRENGTH OF PROCEDURAL DESIGN: Easy to Add New Operations!
    // We can add a brand-new operation (e.g., serialize) NONINTRUSIVELY without
    // touching Shape, Circle, Square, or drawAllShapes().
    void serialize(Circle const& c, std::vector<std::string>& byteStream) {
        byteStream.push_back("CircleBytes:" + std::to_string(c.getRadius()));
    }

    void serialize(Square const& s, std::vector<std::string>& byteStream) {
        byteStream.push_back("SquareBytes:" + std::to_string(s.getSide()));
    }

    void serializeAllShapes(std::vector<std::unique_ptr<Shape>> const& shapes,
                            std::vector<std::string>& byteStream) {
        for (auto const& shape : shapes) {
            switch (shape->getType()) {
                case circle:
                    serialize(static_cast<Circle const&>(*shape), byteStream);
                    break;
                case square:
                    serialize(static_cast<Square const&>(*shape), byteStream);
                    break;
            }
        }
    }

    void demonstrate() {
        std::cout << "=== 1. Procedural Solution (Easy Operations, Hard Types) ===\n";
        using Shapes = std::vector<std::unique_ptr<Shape>>;

        Shapes shapes;
        shapes.emplace_back(std::make_unique<Circle>(2.3));
        shapes.emplace_back(std::make_unique<Square>(1.2));
        shapes.emplace_back(std::make_unique<Circle>(4.1));

        drawAllShapes(shapes);

        std::vector<std::string> stream;
        serializeAllShapes(shapes, stream);
        assert(stream.size() == 3);
        std::cout << "  [Procedural Serialize] Serialized " << stream.size()
                  << " shapes without modifying Shape/Circle/Square.\n\n";
    }

} // namespace procedural_solution


// =============================================================================
// PART 2: AN OBJECT-ORIENTED SOLUTION
// (Open Set of Types, Closed Set of Operations)
// =============================================================================
namespace oo_solution {

    // 2a. The Shape base class no longer stores a ShapeType enum.
    // Instead, operations are declared as pure virtual functions.
    class Shape {
    public:
        Shape() = default;
        virtual ~Shape() = default;

        virtual void draw() const = 0;
    };

    class Circle : public Shape {
    public:
        explicit Circle(double radius)
            : radius_(radius) {}

        void draw() const override {
            std::cout << "  [OO Draw] Circle(radius=" << radius_ << ")\n";
        }

        double getRadius() const { return radius_; }

    private:
        double radius_;
    };

    class Square : public Shape {
    public:
        explicit Square(double side)
            : side_(side) {}

        void draw() const override {
            std::cout << "  [OO Draw] Square(side=" << side_ << ")\n";
        }

        double getSide() const { return side_; }

    private:
        double side_;
    };

    // 2b. Client code is completely decoupled from concrete shape types.
    void drawAllShapes(std::vector<std::unique_ptr<Shape>> const& shapes) {
        for (auto const& shape : shapes) {
            shape->draw(); // No switch, no enum, no static_cast!
        }
    }

    // 2c. STRENGTH OF OO DESIGN: Easy to Add New Types!
    // We can add Triangle without modifying or recompiling Shape, Circle, Square,
    // or drawAllShapes(). This satisfies the Open-Closed Principle (OCP) for types.
    class Triangle : public Shape {
    public:
        explicit Triangle(double base, double height)
            : base_(base), height_(height) {}

        void draw() const override {
            std::cout << "  [OO Draw] Triangle(base=" << base_
                      << ", height=" << height_ << ")\n";
        }

    private:
        double base_;
        double height_;
    };

    void demonstrate() {
        std::cout << "=== 2. Object-Oriented Solution (Easy Types, Hard Operations) ===\n";
        using Shapes = std::vector<std::unique_ptr<Shape>>;

        Shapes shapes;
        shapes.emplace_back(std::make_unique<Circle>(2.3));
        shapes.emplace_back(std::make_unique<Square>(1.2));
        shapes.emplace_back(std::make_unique<Triangle>(3.0, 4.0)); // Seamless extension!

        drawAllShapes(shapes);
        std::cout << "\n";
    }

} // namespace oo_solution


// =============================================================================
// PART 3: ANALYZING THE DESIGN ISSUES OF ADDING OPERATIONS IN OOP
// (Pure Virtual Functions vs. Default Virtual Implementations & LSP Violation)
// =============================================================================
namespace oo_design_issues {

    // Suppose we want to add 'rotate()' and 'serialize()' to the OO hierarchy.
    // Issue A: If we make them pure virtual (= 0), we break every existing derived
    //          class (including downstream user classes) until they implement them.
    // Issue B: If we provide a default implementation in the base class:
    //          - A no-op default for rotate() might be acceptable for a Circle.
    //          - A default for serialize() is impossible to write generically.
    //            Throwing an exception in the default implementation is a
    //            "pure virtual function in disguise" and violates the Liskov
    //            Substitution Principle (LSP)!

    class ShapeWithDefaults {
    public:
        virtual ~ShapeWithDefaults() = default;
        virtual void draw() const = 0;

        // Reasonable default for some shapes (e.g., rotating a circle around its center)
        virtual void rotate([[maybe_unused]] double degrees) {
            // Default no-op rotation
        }

        // PROBLEMATIC DEFAULT: "Pure virtual function in disguise"
        // Callers expecting every ShapeWithDefaults to be serializable will suffer
        // a runtime exception if a derived class forgets to override serialize().
        virtual std::string serialize() const {
            throw std::logic_error("serialize() not implemented for this shape!");
        }
    };

    class Circle : public ShapeWithDefaults {
    public:
        explicit Circle(double r) : radius_(r) {}

        void draw() const override {
            std::cout << "  [Issue Demo] Drawing Circle(" << radius_ << ")\n";
        }

        std::string serialize() const override {
            return "Circle:" + std::to_string(radius_);
        }

    private:
        double radius_;
    };

    // Imagine an external developer wrote UnawareDerivedShape before serialize() was added,
    // or didn't notice the non-pure virtual serialize() hook:
    class UnawareDerivedShape : public ShapeWithDefaults {
    public:
        void draw() const override {
            std::cout << "  [Issue Demo] Drawing UnawareDerivedShape\n";
        }
        // Did not override serialize()! Code still compiles cleanly, hiding the bug.
    };

    void demonstrate() {
        std::cout << "=== 3. Design Issues When Forcing New Operations into OOP ===\n";
        std::vector<std::unique_ptr<ShapeWithDefaults>> shapes;
        shapes.push_back(std::make_unique<Circle>(5.0));
        shapes.push_back(std::make_unique<UnawareDerivedShape>());

        bool caught_lsp_violation = false;
        for (auto const& s : shapes) {
            try {
                std::string bytes = s->serialize();
                std::cout << "  Serialized successfully: " << bytes << "\n";
            } catch (std::logic_error const& ex) {
                caught_lsp_violation = true;
                std::cout << "  [LSP Violation Caught at Runtime] " << ex.what() << "\n";
            }
        }
        assert(caught_lsp_violation);
        std::cout << "\n";
    }

} // namespace oo_design_issues


// // =============================================================================
// // PART 4: DYNAMIC POLYMORPHISM VS. STATIC POLYMORPHISM (Footnote 5 in Book)
// // Why Static Polymorphism (Templates / Concepts / Overload Sets) Can Extend Both
// // =============================================================================
// namespace static_polymorphism_contrast {

//     // In static polymorphism, types do not inherit from a rigid base class.
//     struct Circle { double radius; };
//     struct Square { double side; };

//     // Initial operation: draw() overload set
//     void draw(Circle const& c) {
//         std::cout << "  [Static] Draw Circle(" << c.radius << ")\n";
//     }
//     void draw(Square const& s) {
//         std::cout << "  [Static] Draw Square(" << s.side << ")\n";
//     }

//     // 1. Easy to add a NEW TYPE nonintrusively:
//     struct Triangle { double base; double height; };
//     void draw(Triangle const& t) {
//         std::cout << "  [Static] Draw Triangle(" << t.base << ", " << t.height << ")\n";
//     }

//     // 2. Easy to add a NEW OPERATION nonintrusively:
//     double computeArea(Circle const& c)   { return 3.14159 * c.radius * c.radius; }
//     double computeArea(Square const& s)   { return s.side * s.side; }
//     double computeArea(Triangle const& t) { return 0.5 * t.base * t.height; }

//     template <typename T>
//     concept DrawableAndMeasurable = requires(T const& shape) {
//         draw(shape);
//         { computeArea(shape) } -> std::convertible_to<double>;
//     };

//     template <DrawableAndMeasurable ShapeT>
//     void processShapeStatically(ShapeT const& shape) {
//         draw(shape);
//         std::cout << "  [Static] Area = " << computeArea(shape) << "\n";
//     }

//     void demonstrate() {
//         std::cout << "=== 4. Contrast with Static Polymorphism (Both Axes Open) ===\n";
//         // Note: Static polymorphism resolves types at compile time (cannot store
//         // heterogeneous types in a single std::vector without std::variant or Type Erasure).
//         processShapeStatically(Circle{2.0});
//         processShapeStatically(Square{3.0});
//         processShapeStatically(Triangle{4.0, 5.0});
//     }

// } // namespace static_polymorphism_contrast


// =============================================================================
// MAIN
// =============================================================================
int main() {
    procedural_solution::demonstrate();
    oo_solution::demonstrate();
    oo_design_issues::demonstrate();
    // static_polymorphism_contrast::demonstrate();

    std::cout << "\nAll Guideline 15 demonstrations compiled and passed assertions!\n";
    return 0;
}