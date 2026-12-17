#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <span>
#include <variant>
#include <vector>

// ============================================================================
// PART 1: Classic GoF Reference Semantics (Pointers, Inheritance, Heap Scatter)
// ============================================================================
namespace gof_ref {

class Shape {
public:
    virtual ~Shape() = default;
    virtual void scale(double factor) = 0;
    virtual void draw() const = 0;
};

class Circle : public Shape {
    double radius_;
public:
    explicit Circle(double r) : radius_(r) {}
    void scale(double factor) override { radius_ *= factor; }
    void draw() const override {
        std::cout << "  GoF Circle(r=" << radius_ << ")\n";
    }
};

class Square : public Shape {
    double side_;
public:
    explicit Square(double s) : side_(s) {}
    void scale(double factor) override { side_ *= factor; }
    void draw() const override {
        std::cout << "  GoF Square(s=" << side_ << ")\n";
    }
};

void demonstrate() {
    std::cout << "=== PART 1: Classic GoF Reference Semantics ===\n";

    // 1. Separate heap allocations + virtual dispatch + nullability overhead
    std::vector<std::unique_ptr<Shape>> shapes;
    shapes.push_back(std::make_unique<Circle>(5.0));
    shapes.push_back(std::make_unique<Square>(3.0));
    shapes.push_back(nullptr); // Valid state for a pointer -> forces null checks
    shapes.push_back(std::make_unique<Circle>(2.0));

    std::cout << "Heap object addresses (often scattered across RAM):\n";
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        if (!shapes[i]) { // Null check required everywhere
            std::cout << "  shapes[" << i << "] -> nullptr (skipped)\n";
            continue;
        }
        std::cout << "  shapes[" << i << "] @ "
                  << static_cast<const void*>(shapes[i].get()) << "\n";
    }

    // 2. Aliasing & "action at a distance" via shared ownership
    auto shared_circle = std::make_shared<Circle>(10.0);
    auto alias = shared_circle; // Shallow copy: both handles point to the same object

    alias->scale(0.5); // Mutating 'alias' silently mutates 'shared_circle'

    std::cout << "Aliasing side effect (mutated alias, inspecting original):\n";
    shared_circle->draw(); // Prints r=5, breaking local reasoning
    std::cout << '\n';
}

} // namespace gof_ref

// ============================================================================
// PART 2: Modern Reference Semantics Pitfalls (std::span)
// ============================================================================
namespace modern_ref {

void demonstrate() {
    std::cout << "=== PART 2: Modern Reference Semantics (std::span) ===\n";

    std::vector<int> v{1, 2, 3, 4};

    // 1. Shallow const + Aliasing
    // 'const std::span<int>' prevents rebinding 's', NOT mutating the elements!
    const std::span<int> s{v};
    s[1] = 42; // Compiles! Silently modifies v[1]

    std::cout << "After s[1] = 42 on 'const std::span<int>', v[1] is now: "
              << v[1] << '\n';

    // 2. Lifetime hazard: container reallocation invalidates the non-owning view
    const auto span_target_addr = reinterpret_cast<std::uintptr_t>(s.data());
    const auto old_capacity = v.capacity();

    // Push elements until the vector is forced to allocate a new buffer
    while (v.capacity() == old_capacity) {
        v.push_back(99);
    }

    const auto new_vector_addr = reinterpret_cast<std::uintptr_t>(v.data());

    std::cout << std::hex << std::showbase
              << "  Span still points to freed buffer: " << span_target_addr << '\n'
              << "  Vector moved to new buffer:        " << new_vector_addr << '\n'
              << std::dec << std::noshowbase;
    // DANGER: Reading or writing s[0] here would be Undefined Behavior!
    std::cout << "  (Dereferencing 's' now would be Undefined Behavior)\n\n";
}

} // namespace modern_ref

// ============================================================================
// PART 3: Core Value Semantics ("Do as the ints do")
// ============================================================================
namespace value_basics {

// Returning by value is cheap in modern C++ (guaranteed copy elision / move semantics)
std::vector<int> make_sequence() {
    std::vector<int> result{1, 2, 3, 4};
    return result; // NRVO or move: no deep copy, zero lifetime risk
}

void demonstrate() {
    std::cout << "=== PART 3: Value Semantics Basics ===\n";

    std::vector<int> v1 = make_sequence();
    std::vector<int> v2 = v1; // Deep, independent copy (no aliasing)

    // Mutating v2 cannot affect v1
    v2[1] = 42;

    // Reallocating v1 cannot invalidate v2
    v1.reserve(v1.capacity() * 4 + 10);
    v1.push_back(5);

    std::cout << "v1[1] = " << v1[1] << " (untouched by v2[1] = 42)\n";
    std::cout << "v2[1] = " << v2[1] << " (completely independent of v1 reallocation)\n";

    // True const propagation: 'const' protects the logical value, not just a handle
    const std::vector<int> cv = v1;
    // cv[0] = 99; // Compile error! True immutability.
    std::cout << "const vector size: " << cv.size() << " (elements truly immutable)\n\n";
}

} // namespace value_basics

// ============================================================================
// PART 4: Value-Semantic Polymorphism (GoF Without Reference Semantics)
// ============================================================================
namespace value_poly {

// Plain value types: no base class, no virtual functions, no vptr overhead
class Circle {
    double radius_;
public:
    explicit Circle(double r) : radius_(r) {}
    void scale(double factor) { radius_ *= factor; }
    void draw() const {
        std::cout << "  Value Circle(r=" << radius_ << ")\n";
    }
};

class Square {
    double side_;
public:
    explicit Square(double s) : side_(s) {}
    void scale(double factor) { side_ *= factor; }
    void draw() const {
        std::cout << "  Value Square(s=" << side_ << ")\n";
    }
};

// Closed-set polymorphism with value semantics
using Shape = std::variant<Circle, Square>;

void demonstrate() {
    std::cout << "=== PART 4: Value-Semantic Polymorphism (std::variant) ===\n";

    // Single contiguous allocation; no nullptr possible; no virtual dispatch
    std::vector<Shape> shapes;
    shapes.emplace_back(Circle{5.0});
    shapes.emplace_back(Square{3.0});
    shapes.emplace_back(Circle{2.0});

    std::cout << "Contiguous element addresses (stride = sizeof(Shape) = "
              << sizeof(Shape) << " bytes):\n";
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        std::cout << "  shapes[" << i << "] @ "
                  << static_cast<const void*>(&shapes[i]) << '\n';
    }

    // Independent copy -> local reasoning and thread safety by default
    std::vector<Shape> scaled_copy = shapes;
    for (auto& shape : scaled_copy) {
        std::visit([](auto& s) { s.scale(2.0); }, shape);
    }

    std::cout << "Original shapes (guaranteed unchanged):\n";
    for (const auto& shape : shapes) {
        std::visit([](const auto& s) { s.draw(); }, shape);
    }

    std::cout << "Scaled copy (independent values):\n";
    for (const auto& shape : scaled_copy) {
        std::visit([](const auto& s) { s.draw(); }, shape);
    }
    std::cout << '\n';
}

} // namespace value_poly

// ============================================================================
// PART 5: When Reference Semantics IS the Right Choice
// ============================================================================
namespace safe_ref_boundary {

// Short-lived, read-only function parameter:
// - 'const int' prevents accidental mutation (deep read-only view)
// - Caller owns the memory for the entire duration of the call (no dangling)
// - Accepts vector, array, C-array, or subspan with zero copies
int sum_elements(std::span<const int> data) {
    int total = 0;
    for (int x : data) {
        total += x;
    }
    return total;
}

void demonstrate() {
    std::cout << "=== PART 5: Safe Reference Semantics (Function Parameter) ===\n";

    std::vector<int> vec{1, 2, 3, 4};
    std::array<int, 3> arr{10, 20, 30};
    int c_arr[] = {100, 200};

    std::cout << "Sum of vector: " << sum_elements(vec) << '\n';
    std::cout << "Sum of array:  " << sum_elements(arr) << '\n';
    std::cout << "Sum of C-arr:  " << sum_elements(c_arr) << '\n';
    std::cout << "Sum of slice:  " << sum_elements(std::span{vec}.subspan(1, 2)) << '\n';
}

} // namespace safe_ref_boundary

int main() {
    gof_ref::demonstrate();
    modern_ref::demonstrate();
    value_basics::demonstrate();
    value_poly::demonstrate();
    safe_ref_boundary::demonstrate();
    return 0;
}