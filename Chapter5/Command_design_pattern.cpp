// ============================================================================
// Study Guide: The Command Design Pattern (Classic OOP Command + Undo Queue)
// ============================================================================
//
// WHAT IS THE COMMAND DESIGN PATTERN?
//   The Command pattern turns a request or action ("what" to do) into a
//   standalone object that holds all the information needed to perform — and
//   optionally reverse — that action later.
//
//   In short: "Encapsulate *what* is done as an object so you can queue,
//   log, replay, defer, or undo it."
//
// COMMAND vs. STRATEGY (Common Chapter 5 Comparison!):
//   Both patterns look structurally similar (an abstract base class + concrete
//   subclasses + polymorphic dispatch), but their INTENT differs:
//   - Strategy isolates *HOW* a task is performed (swappable algorithms).
//   - Command  isolates *WHAT* operation is requested (first-class actions
//     that can be stored in containers, scheduled, or undone).
//
// PARTICIPANTS IN THIS FILE:
//   1. Receiver (`Charecter`)
//        The domain object that knows how to perform the actual work (`move`).
//   2. Command Interface (`Command`)
//        Abstract base class declaring the common contract (`execute`, `undo`).
//   3. Concrete Command (`Move`)
//        Encapsulates a specific action ("move") plus its parameters (`_x`,
//        `_y`), and delegates execution/undo to the Receiver.
//   4. Client & Invoker (`main()` + `command_queue`)
//        - Client: creates and configures concrete commands (`Move(1, 2)`).
//        - Invoker: stores commands as base `Command` pointers and triggers
//          `execute()` / `undo()` without knowing their concrete types.
//
// WHY USE IT? (Key Benefits & Design Principles)
//   - Decoupling Sender from Receiver:
//       The invoker (`command_queue` loop) doesn't know what a `Move` is or
//       what actions exist — it only calls `execute()` / `undo()`.
//   - Open-Closed Principle (OCP):
//       Adding new commands (e.g., `Jump`, `Attack`, `Teleport`) only requires
//       adding new `Command` subclasses — ZERO changes to the invoker loop!
//   - First-Class Operations:
//       Because commands are objects, you can store them in a `std::vector`
//       (queues, command history, macros, network packets, replay logs).
//   - Undo / Redo Support:
//       Each command knows how to reverse itself; walking history backward
//       (LIFO order) cleanly undoes a sequence of actions.
//
// TRADE-OFFS TO KEEP IN MIND (C++ Perspective):
//   - Pros: Clean undo/redo, deferred/queued execution, extensible action set.
//   - Cons: Heap allocation per command (`std::make_unique`), virtual dispatch,
//           and one class per action type.
//           (If you do NOT need `undo()` or extra metadata, a lightweight
//            `std::function<void(Charecter&)>` with lambdas can replace the
//            whole class hierarchy — see `guideline21_command_pattern.cpp`.)
//
// Compile with C++14 or newer (for `std::make_unique`):
//   g++ -std=c++17 -Wall -Wextra Command_design_pattern.cpp -o command_demo
// ============================================================================

#include <string>
#include <iostream>
#include <vector>
#include <memory>   // Provides std::unique_ptr and std::make_unique for RAII ownership

// ============================================================================
// 1. RECEIVER (`Charecter`)
// ============================================================================
// The Receiver is the target object that actually carries out the business
// logic when a Command is executed. Notice that `Charecter` has NO knowledge
// of the `Command` class — it stays completely decoupled from how actions
// are queued or undone.
struct Charecter{
    // Study tip: `positionX` and `positionY` are uninitialized here (garbage
    // values until `move()` is called). In real code, initialize them:
    //   `int positionX = 0; int positionY = 0;`
    int positionX;
    int positionY;
    std::string name;

    // Study tip: Taking `std::string` by value and moving it (`name(std::move(_name))`)
    // avoids an extra string copy when a temporary/rvalue is passed.
    Charecter(std::string _name): name(_name){

    }

    // Performs the actual state change on the character.
    // IMPORTANT STUDY NOTE (Absolute vs. Relative Movement):
    //   Notice this assigns (`=`) absolute coordinates rather than adding (`+=`)
    //   a relative offset. See `Move::undo()` below for why that matters when
    //   reversing a sequence of moves!
    void move(int x, int y){
        positionX = x;
        positionY = y;
    }

};

// ============================================================================
// 2. COMMAND INTERFACE (`Command`)
// ============================================================================
// Abstract base class defining the uniform interface that the Invoker uses
// to trigger any action, regardless of what concrete command it is.
// Because `execute` and `undo` are pure virtual (`= 0`), `Command` cannot be
// instantiated directly.
class Command{
public:
    // Virtual destructor is ESSENTIAL for polymorphic base classes!
    // When `command_queue` (`std::vector<std::unique_ptr<Command>>`) is
    // destroyed, each `unique_ptr<Command>` deletes its derived object
    // (e.g., `Move`) through a `Command*`. Without a virtual destructor,
    // deleting a derived object via a base pointer is Undefined Behavior.
    virtual ~Command() = default;

    // Pure virtual: runs the action on the given Receiver (`Charecter`).
    //
    // Design Note — Two Ways to Supply the Receiver:
    //   1. Passed as a parameter (used here): `execute(Charecter& c)`
    //      -> The same command object is decoupled from any single character
    //         and could even be applied to multiple characters!
    //   2. Stored inside the Concrete Command (classic GoF variant):
    //      -> `Move` holds a `Charecter&` member so `execute()` takes no args
    //         and the Invoker doesn't even need to know `Charecter` exists.
    virtual void execute(Charecter& c) = 0;

    // Pure virtual: reverses the effect of `execute()` on the Receiver.
    virtual void undo(Charecter& c) = 0;

};

// ============================================================================
// 3. CONCRETE COMMAND (`Move`)
// ============================================================================
// Encapsulates ONE specific request ("move by/to (_x, _y)") along with the
// data required to execute and undo it later.
class Move: public Command{
public:
    // Captures the parameters of the request at creation time.
    // These values live inside the `Move` object until `execute()` / `undo()`
    // are called — even if that happens much later!
    Move(int x, int y): _x(x), _y(y){}

    // `override` tells the compiler to verify that this signature matches a
    // virtual function in `Command` (catches accidental typos/mismatches).
    void execute(Charecter& c)override{
        std::cout <<c.name << " Moved x:" << _x <<" and y: " << _y <<"\n";
        // Delegates the real work to the Receiver (`Charecter`).
        c.move(_x,_y);

    }

    // Reverses the movement.
    //
    // CRITICAL STUDY GOTCHA (How Undo Works in Practice):
    //   Calling `c.move(-_x, -_y)` only restores the exact prior position if
    //   `Charecter::move` adds a RELATIVE delta (`positionX += x; positionY += y;`).
    //   Because `Charecter::move` currently SETS absolute coordinates (`=`),
    //   `c.move(-_x, -_y)` moves to `(-_x, -_y)` instead of the previous `(x, y)`!
    //
    //   In general, there are TWO ways to implement `undo()` in Command:
    //     1. Inverse operation (works for reversible math/deltas like `+= x` / `-= x`).
    //     2. Save previous state (Memento-style): store `_prevX = c.positionX;
    //        _prevY = c.positionY;` inside `execute()`, then restore them in `undo()`.
    void undo(Charecter& c)override{
        std::cout <<c.name << " Undo Moved x:" << -_x <<" and y: " << -_y <<" \n";
         c.move(-_x,-_y);
    }
private:
    // Command payload (state) stored inside the command object.
    // Default member initializers (`= 0`) keep the fields safe by default.
    int _x = 0;
    int _y = 0;
};

// ============================================================================
// 4. CLIENT & INVOKER (`main`)
// ============================================================================
int main(){
    // 1. Create the Receiver that commands will act upon.
    Charecter tarek("Tarek");

    // 2. Create the command queue / history buffer.
    //    - Stores `std::unique_ptr<Command>` (base-class pointers) so it can
    //      hold ANY subclass of `Command` polymorphically without object slicing.
    //    - `std::unique_ptr` gives automatic RAII cleanup when the vector dies.
    std::vector<std::unique_ptr<Command>> command_queue;
    
    // 3. Client step: instantiate concrete `Move` commands and queue them.
    //    Notice that creating a command does NOT execute it yet! This cleanly
    //    separates "deciding what to do" from "actually doing it".
    //    - `std::unique_ptr` is move-only (non-copyable), so `std::move(...)`
    //      transfers ownership from `m1..m4` into `command_queue`.
    //    - `unique_ptr<Move>` implicitly upcasts to `unique_ptr<Command>`.
    //    - Tip: You can also construct inline without local variables:
    //        `command_queue.push_back(std::make_unique<Move>(1, 2));`
    std::unique_ptr<Move> m1 = std::make_unique<Move>(1,2);
    command_queue.push_back(std::move(m1));
    std::unique_ptr<Move> m2 = std::make_unique<Move>(3,4);
    command_queue.push_back(std::move(m2));
    std::unique_ptr<Move>  m3 = std::make_unique<Move>(5,6);
    command_queue.push_back(std::move(m3));
    std::unique_ptr<Move>  m4 = std::make_unique<Move>(-1,-2);
    command_queue.push_back(std::move(m4));

    // 4. Invoker step — EXECUTE in FIFO order (first queued -> first executed):
    //    Calls `execute()` through the base `Command*` using runtime dynamic
    //    dispatch (vtable lookup). This loop works unchanged even if we push
    //    brand-new `Command` subclasses into `command_queue`.
    //    (C++ tip: `for (const auto& cmd : command_queue) cmd->execute(tarek);`
    //     avoids the signed `int` vs unsigned `size_t` comparison warning.)
    for(int i=0; i<command_queue.size(); i++){
        command_queue[i]->execute(tarek);
    }

    // 5. Invoker step — UNDO in LIFO order (last executed -> first undone):
    //    Reversing order is essential for undo! Commands often depend on the
    //    state left behind by earlier commands, so you must unwind them like
    //    a stack: m4 -> m3 -> m2 -> m1.
    //    (C++ tip: Using `rbegin()`/`rend()` reverse iterators avoids any
    //     signed/unsigned underflow pitfalls with `size() - 1`.)
    for(int i=command_queue.size()-1; i >=0; i--){
        command_queue[i]->undo(tarek);
    }

    // When `command_queue` goes out of scope here, each `std::unique_ptr<Command>`
    // automatically deletes its `Move` object via `Command`'s virtual destructor.

    // STUDY EXERCISES TO TRY NEXT:
    //   1. Fix the undo position math:
    //        Print `tarek.positionX` and `tarek.positionY` after each execute
    //        and undo! Try fixing it BOTH ways:
    //          (a) Change `Charecter::move` to relative deltas (`+=`), OR
    //          (b) Save `_prevX` / `_prevY` inside `Move::execute()` and
    //              restore them in `Move::undo()`.
    //   2. Test the Open-Closed Principle (OCP):
    //        Add a `class Rename : public Command` or `class Jump : public Command`,
    //        push it into `command_queue`, and confirm the execute/undo loops
    //        require ZERO changes!
    //   3. Extract a dedicated Invoker class (`CommandManager` / `History`):
    //        Maintain an `undoStack` and `redoStack` (`std::stack` or `std::vector`)
    //        with `executeCommand()`, `undo()`, and `redo()` methods.
    //   4. Compare with Modern C++ & Value Semantics:
    //        See `guideline21_command_pattern.cpp` for how Klaus Iglberger
    //        implements Command in *C++ Software Design* (both classic OOP and
    //        `std::function`-based approaches).
    return 0;
}