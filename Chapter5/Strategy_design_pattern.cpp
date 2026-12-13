// ============================================================================
// Study Guide: The Strategy Design Pattern (Classic OOP Runtime Strategy)
// ============================================================================
//
// WHAT IS THE STRATEGY DESIGN PATTERN?
//   The Strategy pattern defines a family of interchangeable algorithms
//   (behaviors), encapsulates each one in its own class behind a common
//   interface, and lets a "Context" object swap which algorithm it uses —
//   even at runtime — without changing the Context's code.
//
//   In short: "Isolate *how* something is done from *who* uses it."
//
// PARTICIPANTS IN THIS FILE:
//   1. Strategy Interface (`ICombat`)
//        Abstract base class defining the common contract (`Execute()`).
//   2. Concrete Strategies (`NoCombat`, `MeleeCombat`)
//        Specific implementations of the combat behavior.
//   3. Context (`Orc`)
//        Holds a pointer to an `ICombat` strategy and delegates work to it
//        instead of hardcoding combat logic or branching with `if`/`switch`.
//
// WHY USE IT? (Key Design Principles)
//   - Composition over Inheritance:
//       Instead of creating subclasses like `PeacefulOrc`, `MeleeOrc`,
//       `RangedOrc`, `Orc` *has-a* combat strategy that can change dynamically.
//   - Open-Closed Principle (OCP):
//       Adding a new combat style (e.g., `RangedCombat`, `MagicCombat`) only
//       requires adding a new `ICombat` subclass — ZERO changes to `Orc`!
//   - Dependency Inversion Principle (DIP):
//       `Orc` depends only on the abstraction (`ICombat`), not on concrete
//       implementations (`MeleeCombat`).
//   - Eliminates Conditional Logic:
//       Replaces messy `if (state == MELEE) ... else if (state == RANGED) ...`
//       chains inside `Orc::DoActions()` with clean polymorphic dispatch.
//
// TRADE-OFFS TO KEEP IN MIND (C++ Perspective):
//   - Pros: Runtime flexibility (can swap behaviors on a live object), loose
//           coupling, clean separation of concerns.
//   - Cons: Requires heap allocation (`std::make_unique`), pointer indirection,
//           and virtual function dispatch (`vtable` lookup).
//           (If the strategy never needs to change at runtime, compile-time
//            Policy-Based Design with templates avoids this overhead.)
//
// Compile with C++14 or newer (for `std::make_unique`):
//   g++ -std=c++17 -Wall -Wextra Strategy_design_pattern.cpp -o strategy_demo
// ============================================================================

#include <iostream>
#include <memory>   // Provides std::unique_ptr and std::make_unique for RAII ownership

// ============================================================================
// 1. STRATEGY INTERFACE
// ============================================================================
// Defines the common interface shared by all combat algorithms.
// Because `Execute()` is pure virtual (`= 0`), `ICombat` is an abstract class
// and cannot be instantiated directly — it only serves as a base contract.
struct ICombat{
    // Virtual destructor is ESSENTIAL in any polymorphic base class!
    // When `std::unique_ptr<ICombat>` destroys a derived object (e.g.,
    // `MeleeCombat`), the virtual destructor ensures the derived destructor
    // runs first, preventing undefined behavior / memory leaks.
    // (C++11 style tip: `virtual ~ICombat() = default;` is often preferred.)
    virtual ~ICombat(){}

    // Pure virtual function: every concrete strategy MUST implement this.
    // This is the single "hook" that the Context (`Orc`) calls.
    virtual void Execute() = 0;
};

// ============================================================================
// 2. CONCRETE STRATEGIES
// ============================================================================
// Each concrete strategy encapsulates one specific way of performing combat.
// Notice they are completely independent of each other and of `Orc`.

// Concrete Strategy A: "Do nothing / passive" behavior.
// Design bonus: This also demonstrates the **Null Object Pattern** — giving
// `Orc` a safe, valid default strategy so `mCombatStrategy` is never null
// and `DoActions()` doesn't need null checks just to represent "no combat".
struct NoCombat : public ICombat{
    // Study tip: Adding the `override` keyword (`void Execute() override`)
    // is recommended in modern C++ so the compiler catches typos or signature
    // mismatches with the base class.
    void Execute(){
        std::cout << "NoCombat::Execute() \n";
    }
};

// Concrete Strategy B: Melee combat behavior.
// Can be swapped in at runtime whenever the Orc enters melee range.
struct MeleeCombat : public ICombat{
    void Execute(){
        std::cout << "MeleeCombat::Execute() \n";
    }
};

// ============================================================================
// 3. CONTEXT (`Orc`)
// ============================================================================
// The Context is the object whose behavior varies depending on its Strategy.
// Key idea: `Orc` delegates *how* combat happens to `mCombatStrategy`, rather
// than implementing combat itself.
struct Orc{
    // Constructor sets a safe default strategy (`NoCombat`) using Dependency
    // Initialization so the `Orc` is immediately usable right after creation.
    // (Alternative: inject the initial strategy via constructor parameters —
    //  known as Constructor Dependency Injection.)
    Orc(){
        mCombatStrategy = std::make_unique<NoCombat>();
    }

    // Delegates execution to whichever concrete strategy is currently active.
    // At runtime, `mCombatStrategy->Execute()` performs dynamic dispatch via
    // `ICombat`'s vtable to invoke `NoCombat::Execute()`, `MeleeCombat::Execute()`,
    // or any future `ICombat` subclass.
    void DoActions(){
        mCombatStrategy->Execute();
    }

    // Allows swapping the strategy dynamically at runtime!
    // - Takes an rvalue reference (`&&`) to a `std::unique_ptr<ICombat>`,
    //   signaling that ownership of the new strategy is transferred into `Orc`.
    // - `std::move(c)` moves the pointer into `mCombatStrategy`; the previous
    //   strategy owned by `mCombatStrategy` is AUTOMATICALLY destroyed (RAII).
    // - Study tips for production code:
    //     1. Accepting `std::unique_ptr<ICombat> c` *by value* is generally
    //        more idiomatic than `&&` for sink parameters (it guarantees the
    //        caller's pointer is moved-from).
    //     2. Checking `if (c)` (or rejecting `nullptr`) guards against
    //        `DoActions()` dereferencing a null pointer later.
    void SetCombatStrategy(std::unique_ptr<ICombat>&& c){
        mCombatStrategy = std::move(c);
    }

private:
    // Composition over Inheritance:
    // - Stored as a pointer to the base interface (`ICombat`) rather than by
    //   value, which enables runtime polymorphism and avoids object slicing.
    // - `std::unique_ptr` expresses exclusive ownership: each `Orc` owns its
    //   strategy object and automatically frees it on destruction or swap.
    //   (Note: Because `unique_ptr` is non-copyable, `Orc` is move-only unless
    //    you implement custom copy/clone logic.)
    std::unique_ptr<ICombat> mCombatStrategy;

};

// ============================================================================
// 4. CLIENT CODE / USAGE
// ============================================================================
int main(){
    // 1. Create the Context (`Orc`).
    //    Its constructor installs `NoCombat` as the default strategy.
    Orc orc;

    // 2. Execute with the initial strategy -> prints "NoCombat::Execute()".
    orc.DoActions();

    // 3. Dynamically swap the strategy at runtime to `MeleeCombat`.
    //    - `std::make_unique<MeleeCombat>()` allocates a new `MeleeCombat` on
    //      the heap and implicitly converts `unique_ptr<MeleeCombat>` to
    //      `unique_ptr<ICombat>`.
    //    - Inside `SetCombatStrategy`, the old `NoCombat` object is destroyed
    //      automatically when `mCombatStrategy` takes ownership of `MeleeCombat`.
    orc.SetCombatStrategy(std::make_unique<MeleeCombat>());

    // 4. Call the EXACT SAME method on the EXACT SAME `Orc` instance,
    //    now producing different behavior -> prints "MeleeCombat::Execute()".
    orc.DoActions();

    // When `orc` goes out of scope here, `mCombatStrategy` automatically
    // deletes the `MeleeCombat` object through `ICombat`'s virtual destructor.

    // STUDY EXERCISES TO TRY NEXT:
    //   1. Test the Open-Closed Principle:
    //        Add a `struct RangedCombat : public ICombat` and switch `orc` to
    //        it in `main()`. Notice you do NOT have to modify `Orc` at all!
    //   2. Add a STATEFUL strategy:
    //        Give `MeleeCombat` a member variable (e.g., `int mDamage` or
    //        `std::string mWeapon`) passed to its constructor.
    //   3. Pass Context data to the strategy:
    //        Change `Execute()` to `Execute(const Orc& actor)` if strategies
    //        need to read the Orc's health, position, or stamina.
    //   4. Compare with Modern C++ alternatives:
    //        - `std::function<void()>` lets you pass lambdas as strategies
    //          without defining an `ICombat` class hierarchy at all.
    //        - Templates (Policy-Based Design) eliminate heap allocations and
    //          virtual calls when the strategy is known at compile time
    //          (see `guideline19_strategy.cpp`, Section 6).
    return 0;
}