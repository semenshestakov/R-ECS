#include <entityx/entityx.h>
#include <vector>
#include <benchmark/benchmark.h>
#include "BenchmarkClass.hpp"
#include "BenchmarkCommon.hpp"


static void EntityX_Header(benchmark::State& state) { for (auto _ : state) {} }
BENCHMARK(EntityX_Header)
    ->Name("---------------------------------------- EntityX ----------------------------------------");


class EntityXBenchmark : public benchmark::Fixture
{
protected:
    static void CreatePrefab(entityx::Entity e)
    {
        e.assign<Position2d>(Position2d{1.f, 2.f});
        e.assign<Position3d>();
    }
};


BENCHMARK_F(EntityXBenchmark, Create_100k_Entities)(benchmark::State& state)
{
    for (auto _ : state)
    {
        entityx::EventManager events;
        entityx::EntityManager manager(events);
        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
        }

        benchmark::DoNotOptimize(manager.size());
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(EntityXBenchmark, Access_100k_Components)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();

        entityx::EventManager events;
        entityx::EntityManager manager(events);
        std::vector<entityx::Entity> entities;
        entities.reserve(BENCHMARK_N);

        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            entities.push_back(e);
        }
        state.ResumeTiming();

        float sum = 0.f;
        for (auto& e : entities)
        {
            const auto& pos = *e.component<Position2d>();
            benchmark::DoNotOptimize(pos);
            sum += pos.x;
        }

        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(EntityXBenchmark, View_100k)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();
        entityx::EventManager events;
        entityx::EntityManager manager(events);
        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
        }
        state.ResumeTiming();

        size_t count = 0;
        manager.each<Position2d, Position3d>([&](entityx::Entity, Position2d& p2, Position3d& p3)
        {
            benchmark::DoNotOptimize(p2);
            benchmark::DoNotOptimize(p3);
            ++count;
        });

        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(EntityXBenchmark, View_Zero)(benchmark::State& state)
{
    entityx::EventManager events;
    entityx::EntityManager manager(events);

    for (size_t i = 0; i < BENCHMARK_N; ++i)
    {
        auto e = manager.create();
        CreatePrefab(e);
    }
    {
        auto e = manager.create();
        CreatePrefab(e);
        e.assign<UnuseStruct>();
    }

    for (auto _ : state)
    {
        size_t count = 0;

        manager.each<UnuseStruct>([&](entityx::Entity, UnuseStruct&)
        {
            ++count;
        });

        benchmark::DoNotOptimize(count);
    }
}


BENCHMARK_F(EntityXBenchmark, Destroy_100k)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();
        entityx::EventManager events;
        entityx::EntityManager manager(events);
        std::vector<entityx::Entity> entities;
        entities.reserve(BENCHMARK_N);

        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            entities.push_back(e);
        }
        state.ResumeTiming();

        for (auto& e : entities)
            e.destroy();

        benchmark::DoNotOptimize(0);
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_N);
}


BENCHMARK_F(EntityXBenchmark, CreateDestroy_Cycles)(benchmark::State& state)
{
    for (auto _ : state)
    {
        entityx::EventManager events;
        entityx::EntityManager manager(events);
        for (size_t c = 0; c < BENCHMARK_CYCLES; ++c)
        {
            std::vector<entityx::Entity> entities;
            entities.reserve(BENCHMARK_M);

            for (size_t i = 0; i < BENCHMARK_M; ++i)
            {
                auto e = manager.create();
                CreatePrefab(e);
                entities.push_back(e);
            }
            for (auto& e : entities)
                e.destroy();

            benchmark::DoNotOptimize(0);
        }
    }
    state.SetItemsProcessed(state.iterations() * (BENCHMARK_CYCLES * BENCHMARK_M));
}


BENCHMARK_F(EntityXBenchmark, View_AfterFragmentation)(benchmark::State& state)
{
    for (auto _ : state)
    {
        state.PauseTiming();
        entityx::EventManager events;
        entityx::EntityManager manager(events);
        std::vector<entityx::Entity> entities;
        entities.reserve(BENCHMARK_N);

        for (size_t i = 0; i < BENCHMARK_N; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            entities.push_back(e);
        }
        for (size_t i = 0; i < entities.size(); i += 2)
            entities[i].destroy();
        state.ResumeTiming();

        float sum = 0.f;
        size_t count = 0;
        manager.each<Position2d, Position3d>([&](entityx::Entity, Position2d& p2, Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
            ++count;
        });

        benchmark::DoNotOptimize(sum);
        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * (BENCHMARK_N / 2));
}


BENCHMARK_F(EntityXBenchmark, MixedArchetype_View)(benchmark::State& state)
{
    constexpr size_t chunk = BENCHMARK_N / 3;
    for (auto _ : state)
    {
        state.PauseTiming();
        entityx::EventManager events;
        entityx::EntityManager manager(events);

        for (size_t i = 0; i < chunk; ++i)
        {
            auto e = manager.create();
            e.assign<Position2d>(Position2d{1.f, 2.f});
            e.assign<Position3d>();
        }
        for (size_t i = 0; i < chunk; ++i)
        {
            auto e = manager.create();
            e.assign<Position2d>(Position2d{3.f, 4.f});
            e.assign<Velocity2d>();
        }
        for (size_t i = 0; i < chunk; ++i)
        {
            auto e = manager.create();
            e.assign<Position2d>(Position2d{5.f, 6.f});
            e.assign<Position3d>();
            e.assign<Velocity2d>();
        }
        state.ResumeTiming();

        float sum = 0.f;
        size_t count = 0;
        manager.each<Position2d, Position3d>([&](entityx::Entity, Position2d& p2, Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
            ++count;
        });

        benchmark::DoNotOptimize(sum);
        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * (chunk * 2));
}


BENCHMARK_F(EntityXBenchmark, Churn_ThenView)(benchmark::State& state)
{
    std::int64_t processed = 0;
    for (auto _ : state)
    {
        state.PauseTiming();
        entityx::EventManager events;
        entityx::EntityManager manager(events);

        std::vector<entityx::Entity> wave1;
        wave1.reserve(BENCHMARK_N / 2);
        for (size_t i = 0; i < BENCHMARK_N / 2; ++i)
        {
            auto e = manager.create();
            e.assign<Position2d>(Position2d{1.f, 0.f});
            e.assign<Position3d>();
            wave1.push_back(e);
        }
        for (size_t i = 0; i < wave1.size(); i += 2)
            wave1[i].destroy();

        for (size_t i = 0; i < BENCHMARK_N / 2; ++i)
        {
            auto e = manager.create();
            e.assign<Position2d>(Position2d{2.f, 0.f});
            e.assign<Position3d>();
            e.assign<Health>();
        }
        state.ResumeTiming();

        float sum = 0.f;
        size_t count = 0;
        manager.each<Position2d, Position3d>([&](entityx::Entity, Position2d& p2, Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
            ++count;
        });

        benchmark::DoNotOptimize(sum);
        benchmark::DoNotOptimize(count);
        processed += count;
    }
    state.SetItemsProcessed(processed);
}


BENCHMARK_F(EntityXBenchmark, SteadyState_CreateDestroy)(benchmark::State& state)
{
    entityx::EventManager events;
    entityx::EntityManager manager(events);

    {
        std::vector<entityx::Entity> warmup;
        warmup.reserve(BENCHMARK_M);
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            warmup.push_back(e);
        }
        for (auto& e : warmup)
            e.destroy();
    }

    std::vector<entityx::Entity> entities;
    entities.reserve(BENCHMARK_M);

    for (auto _ : state)
    {
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            entities.push_back(e);
        }
        for (auto& e : entities)
            e.destroy();
        entities.clear();

        benchmark::DoNotOptimize(manager.size());
    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_M);
}


BENCHMARK_F(EntityXBenchmark, SteadyState_CreateDestroyView)(benchmark::State& state)
{
    entityx::EventManager events;
    entityx::EntityManager manager(events);

    {
        std::vector<entityx::Entity> warmup;
        warmup.reserve(BENCHMARK_M);
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            warmup.push_back(e);
        }
        for (auto& e : warmup)
            e.destroy();
    }

    std::vector<entityx::Entity> entities;
    entities.reserve(BENCHMARK_M);

    for (auto _ : state)
    {
        for (size_t i = 0; i < BENCHMARK_M; ++i)
        {
            auto e = manager.create();
            CreatePrefab(e);
            entities.push_back(e);
        }

        float sum = 0.f;
        manager.each<Position2d, Position3d>([&](entityx::Entity, Position2d& p2, Position3d& p3)
        {
            sum += p2.x;
            benchmark::DoNotOptimize(p3);
        });
        benchmark::DoNotOptimize(sum);

        for (auto& e : entities)
            e.destroy();
        entities.clear();

    }
    state.SetItemsProcessed(state.iterations() * BENCHMARK_M);
}
