#include <benchmark/benchmark.h>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <string>
#include <vector>
#include "ecs/jobs/ThreadAffinity.hpp"


class RunJsonReporter final : public benchmark::JSONReporter
{
public:
    bool ReportContext(const Context& context) override
    {
        const auto now = std::time(nullptr);
        GetOutputStream()
            << "{\n  \"context\": {\n"
            << "    \"date\": \"" << std::put_time(std::gmtime(&now), "%Y-%m-%dT%H:%M:%SZ") << "\",\n"
            << "    \"cpu_model\": " << std::quoted(RECS_BENCH_CPU) << ",\n"
            << "    \"num_cpus\": " << context.cpu_info.num_cpus << ",\n"
            << "    \"ram_bytes\": " << std::quoted(RECS_BENCH_RAM_BYTES) << ",\n"
            << "    \"os\": " << std::quoted(RECS_BENCH_OS) << ",\n"
            << "    \"architecture\": " << std::quoted(RECS_BENCH_ARCH) << ",\n"
            << "    \"compiler\": " << std::quoted(RECS_BENCH_COMPILER) << ",\n"
            << "    \"build_config\": " << std::quoted(RECS_BENCH_CONFIG) << "\n"
            << "  },\n  \"benchmarks\": [\n";
        return true;
    }
};


int main(int argc, char** argv)
{
    ecs::MarkMainThread();

    std::filesystem::create_directories(RECS_BENCH_DIR);

    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto timestamp = std::chrono::duration_cast<std::chrono::microseconds>(now).count();

    std::string output = "--benchmark_out=" RECS_BENCH_DIR "/recs-" + std::to_string(timestamp) + ".json";
    std::vector<char*> args(argv, argv + argc);

    args.push_back(output.data());
    args.push_back(nullptr);
    ++argc;

    benchmark::Initialize(&argc, args.data());

    RunJsonReporter reporter;
    benchmark::RunSpecifiedBenchmarks(nullptr, &reporter);
    benchmark::Shutdown();
    return 0;
}
