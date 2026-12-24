/**
 ****************************************************************************************
 * @file   ServiceContainer.hpp
 * @brief  Dependency Injection Container - Qt6 Tutorial
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 1.0.0
 *
 * @details
 * ## Qt6 Tutorial: Dependency Injection
 *
 * The ServiceContainer is the heart of the dependency injection (DI) architecture.
 * It allows:
 *   - **Loose coupling:** Components know only interfaces, not implementations
 *   - **Testability:** Easy exchange of implementations for tests
 *   - **Singleton management:** Central administration of service instances
 *
 * ### Why DI with Qt?
 *
 * Qt already has a meta-object system, but:
 *   - The QObject hierarchy is not ideal for service location
 *   - No type-safe interface-to-implementation mapping
 *   - No lifetime management (singleton vs. transient)
 *
 * This container adds these features to Qt.
 *
 * ### Usage
 *
 * ```cpp
 * ServiceContainer container;
 *
 * // 1. Registration: interface → implementation
 * container.registerSingleton<IEventBus, EventBus>();
 * container.registerSingleton<IAudioService, AudioService>();
 *
 * // 2. Registration with a factory (for complex construction)
 * container.registerSingleton<IDatabase>([](ServiceContainer& c) {
 *     return std::make_unique<SqlDatabase>(c.resolve<ILogger>());
 * });
 *
 * // 3. Registration of an existing instance
 * container.registerInstance<ILogger>(std::move(myLogger));
 *
 * // 4. Resolution
 * auto& eventBus = container.resolve<IEventBus>();
 *
 * // 5. Safe resolution (nullptr if not registered)
 * auto* db = container.tryResolve<IDatabase>();
 * ```
 *
 * @see ServiceContainer.md for detailed documentation
 ****************************************************************************************
 */

#pragma once

// =============================================================================
// Includes
// =============================================================================

#include <memory>
#include <unordered_map>
#include <typeindex>
#include <functional>
#include <stdexcept>
#include <mutex>

// =============================================================================
// ServiceContainer
// =============================================================================

/**
 * @class ServiceContainer
 * @brief Type-safe Dependency Injection Container
 *
 * Supports:
 *   - **Singleton:** Same instance on every resolution
 *   - **Transient:** New instance on every resolution
 *   - **Factory:** Lazy instantiation with access to the container
 *   - **Instance:** Direct registration of an existing instance
 *
 * Thread safety (recursive mutex since 2026-07-18 — factories may call resolve() for
 * dependencies, as documented under Usage; before that a deadlock):
 *   - Registration: thread-safe (mutex-protected)
 *   - Resolution: thread-safe for singletons after initialization
 */
class ServiceContainer
{
public:
    // =========================================================================
    // Construction
    // =========================================================================

    ServiceContainer() = default;
    ~ServiceContainer() = default;

    // Non-copyable, non-movable (mutex is not movable)
    ServiceContainer(const ServiceContainer&) = delete;
    ServiceContainer& operator=(const ServiceContainer&) = delete;
    ServiceContainer(ServiceContainer&&) = delete;
    ServiceContainer& operator=(ServiceContainer&&) = delete;

    // =========================================================================
    // Registration: Interface → Implementation
    // =========================================================================

    /**
     * @brief Registers a singleton service (interface → implementation)
     *
     * @tparam TInterface Interface type
     * @tparam TImpl Implementation type (must inherit from TInterface)
     *
     * @code
     * container.registerSingleton<IEventBus, EventBus>();
     * @endcode
     */
    template<typename TInterface, typename TImpl>
    void registerSingleton()
    {
        static_assert(std::is_base_of_v<TInterface, TImpl>,
            "TImpl must derive from TInterface");

        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(TInterface));
        m_factories[key] = [](ServiceContainer&) -> InstancePtr {
            return {new TImpl(), [](void* p) { delete static_cast<TImpl*>(p); }};
        };
        m_instances.erase(key);
        m_isTransient[key] = false;
    }

    /**
     * @brief Registers a singleton with a factory function
     *
     * The factory receives a reference to the container for dependencies.
     *
     * @tparam TInterface Interface type
     * @param factory Factory function: (ServiceContainer&) → unique_ptr<TInterface>
     *
     * @code
     * container.registerSingleton<IDatabase>([](ServiceContainer& c) {
     *     return std::make_unique<SqlDatabase>(c.resolve<ILogger>());
     * });
     * @endcode
     */
    template<typename TInterface>
    void registerSingleton(std::function<std::unique_ptr<TInterface>(ServiceContainer&)> factory)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(TInterface));
        m_factories[key] = [factory = std::move(factory)](ServiceContainer& c) -> InstancePtr {
            auto instance = factory(c);
            return {instance.release(), [](void* p) { delete static_cast<TInterface*>(p); }};
        };
        m_instances.erase(key);
        m_isTransient[key] = false;
    }

    /**
     * @brief Registers an existing instance as a singleton
     *
     * @tparam TInterface Interface type
     * @param instance Existing instance (ownership is taken over)
     *
     * @code
     * auto logger = std::make_unique<FileLogger>("app.log");
     * container.registerInstance<ILogger>(std::move(logger));
     * @endcode
     */
    template<typename TInterface>
    void registerInstance(std::unique_ptr<TInterface> instance)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(TInterface));
        InstancePtr ptr{instance.release(), [](void* p) { delete static_cast<TInterface*>(p); }};
        m_instances.insert_or_assign(key, std::move(ptr));
        m_factories.erase(key);
        m_isTransient[key] = false;
    }

    /**
     * @brief Registers a transient service (new instance on every resolution)
     *
     * @tparam TInterface Interface type
     * @tparam TImpl Implementation type
     *
     * @code
     * container.registerTransient<IWorker, BackgroundWorker>();
     * @endcode
     */
    template<typename TInterface, typename TImpl>
    void registerTransient()
    {
        static_assert(std::is_base_of_v<TInterface, TImpl>,
            "TImpl must derive from TInterface");

        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(TInterface));
        m_factories[key] = [](ServiceContainer&) -> InstancePtr {
            return {new TImpl(), [](void* p) { delete static_cast<TImpl*>(p); }};
        };
        m_instances.erase(key);
        m_isTransient[key] = true;
    }

    // =========================================================================
    // Resolution
    // =========================================================================

    /**
     * @brief Resolves a service
     *
     * @tparam T Service type
     * @return Reference to the service
     * @throws std::runtime_error if the service is not registered
     *
     * @code
     * auto& eventBus = container.resolve<IEventBus>();
     * @endcode
     */
    template<typename T>
    T& resolve()
    {
        auto* ptr = tryResolve<T>();
        if (ptr == nullptr)
        {
            throw std::runtime_error(
                std::string("Service not registered: ") + typeid(T).name());
        }
        return *ptr;
    }

    /**
     * @brief Tries to resolve a service
     *
     * @tparam T Service type
     * @return Pointer to the service or nullptr if not registered
     *
     * @code
     * if (auto* db = container.tryResolve<IDatabase>()) {
     *     db->connect();
     * }
     * @endcode
     */
    template<typename T>
    T* tryResolve()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(T));

        // Already instantiated?
        auto instanceIt = m_instances.find(key);
        if (instanceIt != m_instances.end())
        {
            return static_cast<T*>(instanceIt->second.get());
        }

        // Factory present?
        auto factoryIt = m_factories.find(key);
        if (factoryIt == m_factories.end())
        {
            return nullptr;
        }

        // Transient? Not obtainable via resolve/tryResolve: the instance
        // would die when leaving this function (dangling pointer,
        // bug until 2026-07-19). Transients are available only via createTransient().
        auto transientIt = m_isTransient.find(key);
        if (transientIt != m_isTransient.end() && transientIt->second)
        {
            return nullptr;
        }

        // Singleton: create and store the instance
        auto instance = factoryIt->second(*this);
        T* ptr = static_cast<T*>(instance.get());
        m_instances.insert_or_assign(key, std::move(instance));

        return ptr;
    }

    /**
     * @brief Creates a new transient instance
     *
     * @tparam T Service type
     * @return unique_ptr to the new instance
     * @throws std::runtime_error if the service is not registered
     *
     * @code
     * auto worker = container.createTransient<IWorker>();
     * @endcode
     */
    template<typename T>
    std::unique_ptr<T> createTransient()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(T));

        auto factoryIt = m_factories.find(key);
        if (factoryIt == m_factories.end())
        {
            throw std::runtime_error(
                std::string("Service not registered: ") + typeid(T).name());
        }

        auto instance = factoryIt->second(*this);
        T* ptr = static_cast<T*>(instance.release());
        return std::unique_ptr<T>(ptr);
    }

    // =========================================================================
    // Query
    // =========================================================================

    /**
     * @brief Checks whether a service is registered
     *
     * @tparam T Service type
     * @return true if registered
     */
    template<typename T>
    [[nodiscard]] bool has() const
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(T));
        return m_factories.find(key) != m_factories.end() ||
               m_instances.find(key) != m_instances.end();
    }

    // =========================================================================
    // Management
    // =========================================================================

    /**
     * @brief Removes a service
     *
     * @tparam T Service type
     */
    template<typename T>
    void unregister()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        auto key = std::type_index(typeid(T));
        m_factories.erase(key);
        m_instances.erase(key);
        m_isTransient.erase(key);
    }

    /**
     * @brief Removes all registrations
     */
    void clear()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        m_factories.clear();
        m_instances.clear();
        m_isTransient.clear();
    }

private:
    // =========================================================================
    // Private Types
    // =========================================================================

    using Deleter = void(*)(void*);
    using InstancePtr = std::unique_ptr<void, Deleter>;
    using Factory = std::function<InstancePtr(ServiceContainer&)>;

    // =========================================================================
    // Private Members
    // =========================================================================

    mutable std::recursive_mutex m_mutex;
    std::unordered_map<std::type_index, Factory> m_factories;
    std::unordered_map<std::type_index, InstancePtr> m_instances;
    std::unordered_map<std::type_index, bool> m_isTransient;
};
