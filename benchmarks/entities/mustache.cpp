#include <mustache/ecs/ecs.hpp>
#include <string>
#include <vector>
#include <benchmark/benchmark.h>
#include "BenchmarkClass.hpp"
#include "BenchmarkCommon.hpp"


static void Mustache_Header(benchmark::State& state) { for (auto _ : state) {} }
BENCHMARK(Mustache_Header)
    ->Name("---------------------------------------- Mustache ----------------------------------------");


class MustacheBenchmark : public benchmark::Fixture
{
protected:
    static constexpr auto worldId = mustache::WorldId::make(0);

    static bool CheckCount(benchmark::State& state, size_t actual, size_t expected)
    {
        if (actual == expected)
            return true;

        state.SkipWithError("Expected " + std::to_string(expected) + " entities, got " + std::to_string(actual));
        return false;
    }

    static mustache::Entity CreatePrefab(mustache::EntityManager& manager)
    {
        return manager.begin().assign<Position2d>(1.f, 2.f).assign<Position3d>().end();
    }
};


BENCHMARK_F(MustacheBenchmark, Create_100k_Entities)(benchmark::State& state)
{
    for (auto _ : state)
    {
        mustache::World world{worldId};
        auto& manager = world.entities();
        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            (void) CreatePrefab(manager);
        }

        benchmark::DoNotOptimize(manager.getArchetype<Position2d, Position3d>().size());
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(MustacheBenchmark, Access_100k_Components)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();

        mustache::World world{worldId};
        auto& manager = world.entities();
        std::vector<mustache::Entity> entities;
        entities.reserve(BENCHMARK_N);

        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = CreatePrefab(manager);
            entities.push_back(e);
        }
        state.ResumeTiming();

        float sum = 0.f;
        for (auto& e : entities)
        {
            const auto& pos = *manager.getComponent<const Position2d>(e);
            benchmark::DoNotOptimize(pos);
            sum += pos.x;
        }

        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(MustacheBenchmark, View_100k)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();
        mustache::World world{worldId};
        auto& manager = world.entities();
        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            (void) CreatePrefab(manager);
        }
        state.ResumeTiming();

        size_t count = 0;
        manager.forEach([&](const Position2d& p2, const Position3d& p3)
        {
            benchmark::DoNotOptimize(p2);
            benchmark::DoNotOptimize(p3);
            ++count;
        }, mustache::JobRunMode::kCurrentThread);

        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(MustacheBenchmark, View_Zero)(benchmark::State& state)
{
    mustache::World world{worldId};
    auto& manager = world.entities();

    for (size_t i = 0; i < BENCHMARK_N; ++i)
    {
        (void) CreatePrefab(manager);
    }
    {
        (void) manager.begin().assign<Position2d>(1.f, 2.f).assign<Position3d>().assign<UnuseStruct>().end();
    }

    for (auto _ : state)
    {
        size_t count = 0;

        manager.forEach([&](const UnuseStruct&)
        {
            ++count;
        }, mustache::JobRunMode::kCurrentThread);

        benchmark::DoNotOptimize(count);
    }
}


BENCHMARK_F(MustacheBenchmark, Destroy_100k)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();
        mustache::World world{worldId};
        auto& manager = world.entities();
        std::vector<mustache::Entity> entities;
        entities.reserve(BENCHMARK_N);

        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = CreatePrefab(manager);
            entities.push_back(e);
        }
        state.ResumeTiming();

        for (auto& e : entities)
            manager.destroyNow(e);

        if (!CheckCount(state, manager.getArchetype<Position2d, Position3d>().size(), 0))
            return;
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(MustacheBenchmark, CreateDestroy_Cycles)(benchmark::State& state)
{
    for (auto _ : state)
    {
        mustache::World world{worldId};
        auto& manager = world.entities();
        for (size_t c = 0; c < BENCHMARK_CYCLES; ++c)
        {
            std::vector<mustache::Entity> entities;
            entities.reserve(BENCHMARK_M);

            for (size_t i = 0; i < BENCHMARK_M; ++i)
            {
                auto e = CreatePrefab(manager);
                entities.push_back(e);
            }
            for (auto& e : entities)
                manager.destroyNow(e);

            if (!CheckCount(state, manager.getArchetype<Position2d, Position3d>().size(), 0))
                return;
        }
    }
    state.SetItemsProcessed(state.iterations() * (BENCHMARK_CYCLES * BENCHMARK_M));
}


BENCHMARK_F(MustacheBenchmark, View_AfterFragmentation)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();
        mustache::World world{worldId};
        auto& manager = world.entities();
        std::vector<mustache::Entity> entities;
        entities.reserve(BENCHMARK_N);

        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = CreatePrefab(manager);
            entities.push_back(e);
        }
        for (size_t i = 0; i < entities.size(); i += 2)
            manager.destroyNow(entities[i]);
        state.ResumeTiming();

        float sum = 0.f;
        size_t count = 0;
        manager.forEach([&](const Position2d& p2, const Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
            ++count;
        }, mustache::JobRunMode::kCurrentThread);

        benchmark::DoNotOptimize(sum);
        if (!CheckCount(state, count, BENCHMARK_N / 2))
            return;
        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * (BENCHMARK_N / 2));
}


BENCHMARK_F(MustacheBenchmark, MixedArchetype_View)(benchmark::State& state)
{
    constexpr size_t chunk = BENCHMARK_N / 3;
    for (auto _ : state)
    {
        state.PauseTiming();
        mustache::World world{worldId};
        auto& manager = world.entities();

        for (size_t i = 0; i < chunk; ++i)
        {
            (void) manager.begin().assign<Position2d>(1.f, 2.f).assign<Position3d>().end();
        }
        for (size_t i = 0; i < chunk; ++i)
        {
            (void) manager.begin().assign<Position2d>(3.f, 4.f).assign<Velocity2d>().end();
        }
        for (size_t i = 0; i < chunk; ++i)
        {
            (void) manager.begin().assign<Position2d>(5.f, 6.f).assign<Position3d>().assign<Velocity2d>().end();
        }
        state.ResumeTiming();

        float sum = 0.f;
        size_t count = 0;
        manager.forEach([&](const Position2d& p2, const Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
            ++count;
        }, mustache::JobRunMode::kCurrentThread);

        benchmark::DoNotOptimize(sum);
        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * (chunk * 2));
}


BENCHMARK_F(MustacheBenchmark, Churn_ThenView)(benchmark::State& state)
{
    std::int64_t processed = 0;
    for (auto _ : state)
    {
        state.PauseTiming();
        mustache::World world{worldId};
        auto& manager = world.entities();

        std::vector<mustache::Entity> wave1;
        wave1.reserve(BENCHMARK_N / 2);
        for (size_t i = 0; i < BENCHMARK_N / 2; ++i)
        {
            auto e = manager.begin().assign<Position2d>(1.f, 0.f).assign<Position3d>().end();
            wave1.push_back(e);
        }
        for (size_t i = 0; i < wave1.size(); i += 2)
            manager.destroyNow(wave1[i]);

        for (size_t i = 0; i < BENCHMARK_N / 2; ++i)
        {
            (void) manager.begin().assign<Position2d>(2.f, 0.f).assign<Position3d>().assign<Health>().end();
        }
        state.ResumeTiming();

        float sum = 0.f;
        size_t count = 0;
        manager.forEach([&](const Position2d& p2, const Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
            ++count;
        }, mustache::JobRunMode::kCurrentThread);

        benchmark::DoNotOptimize(sum);
        if (!CheckCount(state, count, BENCHMARK_N / 2 + BENCHMARK_N / 4))
            return;
        benchmark::DoNotOptimize(count);
        processed += count;
    }
    state.SetItemsProcessed(processed);
}


BENCHMARK_F(MustacheBenchmark, SteadyState_CreateDestroy)(benchmark::State& state)
{
    mustache::World world{worldId};
    auto& manager = world.entities();

    {
        std::vector<mustache::Entity> warmup;
        warmup.reserve(BENCHMARK_M);
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = CreatePrefab(manager);
            warmup.push_back(e);
        }
        for (auto& e : warmup)
            manager.destroyNow(e);
        if (!CheckCount(state, manager.getArchetype<Position2d, Position3d>().size(), 0))
            return;
    }

    std::vector<mustache::Entity> entities;
    entities.reserve(BENCHMARK_M);

    for (auto _ : state)
    {
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = CreatePrefab(manager);
            entities.push_back(e);
        }
        for (auto& e : entities)
            manager.destroyNow(e);
        entities.clear();

        if (!CheckCount(state, manager.getArchetype<Position2d, Position3d>().size(), 0))
            return;
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_M);
}


BENCHMARK_F(MustacheBenchmark, SteadyState_CreateDestroyView)(benchmark::State& state)
{
    mustache::World world{worldId};
    auto& manager = world.entities();

    {
        std::vector<mustache::Entity> warmup;
        warmup.reserve(BENCHMARK_M);
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = CreatePrefab(manager);
            warmup.push_back(e);
        }
        for (auto& e : warmup)
            manager.destroyNow(e);
        if (!CheckCount(state, manager.getArchetype<Position2d, Position3d>().size(), 0))
            return;
    }

    std::vector<mustache::Entity> entities;
    entities.reserve(BENCHMARK_M);

    for (auto _ : state)
    {
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = CreatePrefab(manager);
            entities.push_back(e);
        }

        float sum = 0.f;
        manager.forEach([&](const Position2d& p2, const Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
        }, mustache::JobRunMode::kCurrentThread);
        benchmark::DoNotOptimize(sum);

        for (auto& e : entities)
            manager.destroyNow(e);
        entities.clear();

        if (!CheckCount(state, manager.getArchetype<Position2d, Position3d>().size(), 0))
            return;
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_M);
}
