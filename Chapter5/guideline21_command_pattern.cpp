// ============================================================================
// C++ Software Design (Klaus Iglberger)
// Guideline 21: Use Command to Isolate What Things Are Done
//
// Compile with:
//   g++ -std=c++17 -Wall -Wextra -Wpedantic guideline21_command_pattern.cpp -o guideline21
// ============================================================================

#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <queue>
#include <stack>
#include <string>
#include <utility>
#include <vector>

// ============================================================================
// SECTION 1: Classic Object-Oriented Command Pattern (The Book's Calculator)
// ============================================================================
// Intent: Encapsulate a request ("what" to do) as a standalone object.
// This decouples the Invoker (Calculator) from concrete operations, adheres to
// the Open-Closed Principle (OCP), and enables undo/redo history.

namespace classic_command {

// 1. Abstract Command Interface
class CalculatorCommand {
public:
    virtual ~CalculatorCommand() = default;

    // Performs the operation on the current value and returns the new value
    virtual int execute(int i) const = 0;

    // Reverses the operation on the current value and returns the previous value
    virtual int undo(int i) const = 0;

    // Optional helper for logging/tracing commands
    virtual std::string describe() const = 0;
};

// 2. Concrete Commands: each encapsulates "what" to do + required state
class Add final : public CalculatorCommand {
public:
    explicit Add(int operand) : operand_(operand) {}

    int execute(int i) const override {
        return i + operand_;
    }

    int undo(int i) const override {
        return i - operand_;
    }

    std::string describe() const override {
        return "Add(" + std::to_string(operand_) + ")";
    }

private:
    int operand_{};
};

class Subtract final : public CalculatorCommand {
public:
    explicit Subtract(int operand) : operand_(operand) {}

    int execute(int i) const override {
        return i - operand_;
    }

    int undo(int i) const override {
        return i + operand_;
    }

    std::string describe() const override {
        return "Subtract(" + std::to_string(operand_) + ")";
    }

private:
    int operand_{};
};

// Open-Closed Principle in action:
// We can add a new command without modifying Calculator at all.
class Negate final : public CalculatorCommand {
public:
    int execute(int i) const override { return -i; }
    int undo(int i) const override    { return -i; }
    std::string describe() const override { return "Negate()"; }
};

// 3. Invoker: Knows ONLY the abstract CalculatorCommand interface
class Calculator {
public:
    void compute(std::unique_ptr<CalculatorCommand> command) {
        current_ = command->execute(current_);
        std::cout << "  [Execute] " << command->describe()
                  << " -> result = " << current_ << "\n";
        stack_.push(std::move(command));
    }

    void undoLast() {
        if (stack_.empty()) {
            std::cout << "  [Undo]    Nothing to undo.\n";
            return;
        }

        auto command = std::move(stack_.top());
        stack_.pop();

        current_ = command->undo(current_);
        std::cout << "  [Undo]    " << command->describe()
                  << " -> result = " << current_ << "\n";
    }

    int result() const {
        return current_;
    }

    void clear() {
        current_ = 0;
        CommandStack{}.swap(stack_);
    }

private:
    using CommandStack = std::stack<std::unique_ptr<CalculatorCommand>>;

    int current_{0};
    CommandStack stack_;
};

void runDemo() {
    std::cout << "=== 1. Classic Command Pattern (Calculator + Undo + OCP) ===\n";
    Calculator calc;

    auto op1 = std::make_unique<Add>(3);       // 0 + 3 = 3
    auto op2 = std::make_unique<Add>(7);       // 3 + 7 = 10
    auto op3 = std::make_unique<Subtract>(4);  // 10 - 4 = 6
    auto op4 = std::make_unique<Negate>();     // -6 (added without editing Calculator)

    calc.compute(std::move(op1));
    calc.compute(std::move(op2));
    calc.compute(std::move(op3));
    calc.compute(std::move(op4));

    std::cout << "  Current result: " << calc.result() << "\n";

    calc.undoLast();  // undoes Negate -> 6
    calc.undoLast();  // undoes Subtract(4) -> 10
    std::cout << "  Result after 2 undos: " << calc.result() << "\n\n";
}

} // namespace classic_command

// ============================================================================
// SECTION 2: Treating Operations as First-Class Objects (Queuing & Logging)
// ============================================================================
// Because commands are self-contained objects, they can be queued for deferred
// execution, batched into macros, serialized, or logged.

namespace queuing_and_logging {

using classic_command::Add;
using classic_command::Calculator;
using classic_command::CalculatorCommand;
using classic_command::Subtract;

void runDemo() {
    std::cout << "=== 2. Queuing / Deferred Execution of Commands ===\n";

    // Build a queue of commands without executing them immediately
    std::queue<std::unique_ptr<CalculatorCommand>> jobQueue;
    jobQueue.push(std::make_unique<Add>(10));
    jobQueue.push(std::make_unique<Add>(25));
    jobQueue.push(std::make_unique<Subtract>(5));

    std::cout << "  Queued " << jobQueue.size() << " commands. Executing later...\n";

    Calculator calc;
    while (!jobQueue.empty()) {
        calc.compute(std::move(jobQueue.front()));
        jobQueue.pop();
    }

    std::cout << "  Final queued batch result: " << calc.result() << "\n\n";
}

} // namespace queuing_and_logging

// ============================================================================
// SECTION 3: Command vs. Strategy (Identical Structure, Different Intent)
// ============================================================================
// Guideline 21 emphasizes that Strategy (Guideline 19) and Command have nearly
// identical UML diagrams and C++ structures, yet fundamentally different intent:
//
//   - Strategy answers "HOW" a specific task is performed.
//   - Command  answers "WHAT" task is performed.
//
// Iglberger illustrates this directly with the C++ Standard Library:
//   - std::sort takes a Strategy (comparator): HOW to order elements.
//   - std::for_each takes a Command (callable): WHAT to do to each element.

namespace command_vs_strategy {

void printVec(const std::string& label, const std::vector<int>& v) {
    std::cout << "  " << label << ": [ ";
    for (int x : v) {
        std::cout << x << " ";
    }
    std::cout << "]\n";
}

void runDemo() {
    std::cout << "=== 3. Command vs. Strategy (C++ STL Examples) ===\n";

    std::vector<int> numbers{5, 2, 9, 1, 7};
    printVec("Original", numbers);

    // STRATEGY: std::sort ALWAYS sorts, but the comparator specifies *HOW*
    // to compare elements (ascending vs. descending).
    auto descendingStrategy = [](int a, int b) { return a > b; };
    std::sort(numbers.begin(), numbers.end(), descendingStrategy);
    printVec("After std::sort (Strategy = HOW to order)", numbers);

    // COMMAND: std::for_each simply iterates; the callable specifies *WHAT*
    // operation to apply to each element (e.g., double every element).
    auto doubleCommand = [](int& x) { x *= 2; };
    std::for_each(numbers.begin(), numbers.end(), doubleCommand);
    printVec("After std::for_each (Command = WHAT to do)", numbers);

    // Rule of thumb from Guideline 21:
    // If an object packages everything needed for an action—especially if it
    // makes sense to queue, log, or undo() it—it is a Command, not a Strategy.
    std::cout << "\n";
}

} // namespace command_vs_strategy

// ============================================================================
// SECTION 4: Shortcomings of Classic Command (Reversibility / Undo Limits)
// ============================================================================
// Not every operation has a simple mathematical inverse (e.g., multiplying by 0,
// resetting to a constant, or performing I/O side effects).
// To support undo() for non-invertible operations, the command must mutate and
// capture a state snapshot (similar to Memento) during execution—increasing
// memory footprint and breaking stateless `const` execute() methods.

namespace reversibility_shortcoming {

class StatefulCommand {
public:
    virtual ~StatefulCommand() = default;
    // Notice execute() can no longer be `const` because it must save prior state!
    virtual int execute(int current) = 0;
    virtual int undo(int current) const = 0;
    virtual std::string describe() const = 0;
};

// Multiplying by 0 loses the original value; you CANNOT divide by 0 in undo()!
class Multiply final : public StatefulCommand {
public:
    explicit Multiply(int factor) : factor_(factor) {}

    int execute(int current) override {
        previousValue_ = current; // Must snapshot state to make undo possible
        return current * factor_;
    }

    int undo(int /*current*/) const override {
        // Cannot rely on `current / factor_` when factor_ == 0
        return previousValue_;
    }

    std::string describe() const override {
        return "Multiply(" + std::to_string(factor_) + ")";
    }

private:
    int factor_{};
    int previousValue_{0}; // Extra state required purely for reversibility
};

void runDemo() {
    std::cout << "=== 4. Shortcoming: Reversibility Limits & State Snapshots ===\n";

    int value = 42;
    Multiply mulByZero(0);

    std::cout << "  Initial value: " << value << "\n";
    value = mulByZero.execute(value);
    std::cout << "  After " << mulByZero.describe() << ": " << value
              << " (original value lost without snapshot!)\n";

    value = mulByZero.undo(value);
    std::cout << "  After undo() using saved snapshot: " << value << "\n\n";
}

} // namespace reversibility_shortcoming

// ============================================================================
// SECTION 5: Modern C++ Value-Semantic Bridge (Toward Guideline 22)
// ============================================================================
// Another shortcoming of the classic GoF Command pattern is boilerplate,
// inheritance coupling, virtual dispatch, and heap allocations (reference
// semantics via std::unique_ptr<CalculatorCommand>).
//
// In modern C++, when operations are lightweight and well-defined, we can
// preserve the Command pattern's intent using value semantics (e.g., a struct
// holding std::function callables or small value types) with zero inheritance.

namespace modern_value_command {

// A value-semantic Command: no base class, no virtual functions, no unique_ptr!
struct Command {
    std::string name;
    std::function<int(int)> execute;
    std::function<int(int)> undo;
};

// Factory helpers create self-contained value-semantic commands
Command makeAdd(int operand) {
    return Command{
        "Add(" + std::to_string(operand) + ")",
        [operand](int i) { return i + operand; },
        [operand](int i) { return i - operand; }
    };
}

Command makeSubtract(int operand) {
    return Command{
        "Subtract(" + std::to_string(operand) + ")",
        [operand](int i) { return i - operand; },
        [operand](int i) { return i + operand; }
    };
}

class ModernCalculator {
public:
    void compute(Command cmd) {
        current_ = cmd.execute(current_);
        std::cout << "  [Execute] " << cmd.name
                  << " -> result = " << current_ << "\n";
        history_.push(std::move(cmd));
    }

    void undoLast() {
        if (history_.empty()) {
            return;
        }
        Command cmd = std::move(history_.top());
        history_.pop();
        current_ = cmd.undo(current_);
        std::cout << "  [Undo]    " << cmd.name
                  << " -> result = " << current_ << "\n";
    }

    int result() const { return current_; }

private:
    int current_{0};
    std::stack<Command> history_; // Stores Commands by VALUE, not by pointer
};

void runDemo() {
    std::cout << "=== 5. Modern C++ Value-Semantic Command (Bridge to Guideline 22) ===\n";

    ModernCalculator calc;
    calc.compute(makeAdd(15));
    calc.compute(makeSubtract(5));

    // Inline custom command without writing a single derived class!
    calc.compute(Command{
        "Double()",
        [](int i) { return i * 2; },
        [](int i) { return i / 2; }
    });

    std::cout << "  Current result: " << calc.result() << "\n";
    calc.undoLast();
    std::cout << "  Result after undo: " << calc.result() << "\n\n";
}

} // namespace modern_value_command

// ============================================================================
// Main Entry Point
// ============================================================================
int main() {
    classic_command::runDemo();
    queuing_and_logging::runDemo();
    command_vs_strategy::runDemo();
    reversibility_shortcoming::runDemo();
    modern_value_command::runDemo();

    return 0;
}
