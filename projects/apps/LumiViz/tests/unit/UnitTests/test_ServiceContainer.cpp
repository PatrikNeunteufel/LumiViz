/**
 ****************************************************************************************
 * @file   test_ServiceContainer.cpp
 * @brief  Unit-Tests für den ServiceContainer (DI)
 *
 * @author Patrik Neunteufel
 * @date   Juli 2026
 *
 * @note   Portiert/adaptiert aus harvest/tests (NewViz2025, Catch2) auf die
 *         LumiViz-API (registerSingleton/registerInstance/registerTransient/
 *         resolve/tryResolve/createTransient/has/unregister/clear).
 ****************************************************************************************
 */

#include <doctest.h>

#include "services/ServiceContainer.hpp"

#include <memory>
#include <stdexcept>
#include <string>

// =============================================================================
// Test-Services
// =============================================================================

namespace
{

class IGreeter
{
public:
    virtual ~IGreeter() = default;
    [[nodiscard]] virtual std::string greet() const = 0;
};

class GermanGreeter : public IGreeter
{
public:
    [[nodiscard]] std::string greet() const override { return "Hallo"; }
};

class EnglishGreeter : public IGreeter
{
public:
    [[nodiscard]] std::string greet() const override { return "Hello"; }
};

class ICounter
{
public:
    virtual ~ICounter() = default;
    virtual int next() = 0;
};

class Counter : public ICounter
{
public:
    int next() override { return ++m_value; }

private:
    int m_value = 0;
};

/// Service mit Abhängigkeit — für Factory-Tests
class IComposite
{
public:
    virtual ~IComposite() = default;
    [[nodiscard]] virtual std::string greetTwice() const = 0;
};

class Composite : public IComposite
{
public:
    explicit Composite(IGreeter& greeter) : m_greeter(greeter) {}
    [[nodiscard]] std::string greetTwice() const override
    {
        return m_greeter.greet() + " " + m_greeter.greet();
    }

private:
    IGreeter& m_greeter;
};

} // namespace

// =============================================================================
// Singleton
// =============================================================================

TEST_CASE("ServiceContainer: singleton returns the same instance on every resolution")
{
    ServiceContainer c;
    c.registerSingleton<ICounter, Counter>();

    auto& first = c.resolve<ICounter>();
    auto& second = c.resolve<ICounter>();

    CHECK(&first == &second);
    CHECK(first.next() == 1);
    CHECK(second.next() == 2); // gleicher Zustand -> gleiche Instanz
}

TEST_CASE("ServiceContainer: interface to implementation mapping")
{
    ServiceContainer c;
    c.registerSingleton<IGreeter, GermanGreeter>();

    CHECK(c.resolve<IGreeter>().greet() == "Hallo");
}

TEST_CASE("ServiceContainer: registering again replaces the implementation")
{
    ServiceContainer c;
    c.registerSingleton<IGreeter, GermanGreeter>();
    CHECK(c.resolve<IGreeter>().greet() == "Hallo");

    c.registerSingleton<IGreeter, EnglishGreeter>();
    CHECK(c.resolve<IGreeter>().greet() == "Hello"); // alte Instanz verworfen
}

// =============================================================================
// Factory & Instanz
// =============================================================================

TEST_CASE("ServiceContainer: factory singleton with dependency resolution")
{
    ServiceContainer c;
    c.registerSingleton<IGreeter, GermanGreeter>();
    c.registerSingleton<IComposite>([](ServiceContainer& container) {
        return std::make_unique<Composite>(container.resolve<IGreeter>());
    });

    CHECK(c.resolve<IComposite>().greetTwice() == "Hallo Hallo");
}

TEST_CASE("ServiceContainer: registerInstance keeps the instance that is passed")
{
    ServiceContainer c;
    auto greeter = std::make_unique<EnglishGreeter>();
    IGreeter* raw = greeter.get();

    c.registerInstance<IGreeter>(std::move(greeter));

    CHECK(&c.resolve<IGreeter>() == raw);
}

// =============================================================================
// Transient
// =============================================================================

TEST_CASE("ServiceContainer: createTransient creates a new instance every time")
{
    ServiceContainer c;
    c.registerTransient<ICounter, Counter>();

    auto a = c.createTransient<ICounter>();
    auto b = c.createTransient<ICounter>();

    CHECK(a.get() != b.get());
    CHECK(a->next() == 1);
    CHECK(b->next() == 1); // unabhaengiger Zustand
}

TEST_CASE("ServiceContainer: createTransient on something unregistered throws"
          )
{
    ServiceContainer c;
    CHECK_THROWS_AS((void)c.createTransient<ICounter>(), std::runtime_error);
}

// Bug behoben (Phase 4 Schritt 1, 2026-07-19): tryResolve()/resolve() lieferten
// fuer TRANSIENT-Services einen Pointer auf eine sofort zerstoerte Instanz
// (Dangling/UB). Neue Semantik: Transients sind ueber resolve/tryResolve NICHT
// beziehbar (tryResolve -> nullptr, resolve -> wirft) — Ownership nur ueber
// createTransient().
TEST_CASE("ServiceContainer: resolve/tryResolve on a transient returns nullptr or throws")
{
    ServiceContainer c;
    c.registerTransient<ICounter, Counter>();

    CHECK(c.tryResolve<ICounter>() == nullptr);
    CHECK_THROWS_AS((void)c.resolve<ICounter>(), std::runtime_error);

    // createTransient bleibt der gueltige Weg
    auto counter = c.createTransient<ICounter>();
    CHECK(counter->next() == 1);
}

// =============================================================================
// Query & Verwaltung
// =============================================================================

TEST_CASE("ServiceContainer: has/unregister/clear")
{
    ServiceContainer c;
    CHECK_FALSE(c.has<IGreeter>());

    c.registerSingleton<IGreeter, GermanGreeter>();
    CHECK(c.has<IGreeter>());

    c.unregister<IGreeter>();
    CHECK_FALSE(c.has<IGreeter>());
    CHECK(c.tryResolve<IGreeter>() == nullptr);

    c.registerSingleton<IGreeter, GermanGreeter>();
    c.registerSingleton<ICounter, Counter>();
    c.clear();
    CHECK_FALSE(c.has<IGreeter>());
    CHECK_FALSE(c.has<ICounter>());
}

TEST_CASE("ServiceContainer: resolve on something unregistered throws and tryResolve returns nullptr")
{
    ServiceContainer c;
    CHECK_THROWS_AS((void)c.resolve<IGreeter>(), std::runtime_error);
    CHECK(c.tryResolve<IGreeter>() == nullptr);
}
