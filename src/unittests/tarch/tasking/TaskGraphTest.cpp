// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/tasking/TaskGraph.h"

#include "tarch/tasking/FunctorTask.h"
#include "tarch/tasking/Task.h"
#include "tarch/testing/UnitTest.h"

namespace {
  constexpr int NumberOfTasks          = 64;
  constexpr int NumberOfDependencies   = 32;
  constexpr int ShortDelayMilliseconds = 1;
  constexpr int LongDelayMilliseconds  = 5;

  class CountingTask final : public tarch::tasking::Task {
  public:
    explicit CountingTask(std::atomic<int>& numberOfRuns) :
      _numberOfRuns(numberOfRuns) {}

    CountingTask(const CountingTask& other)            = delete;
    CountingTask(CountingTask&& other)                 = delete;
    CountingTask& operator=(const CountingTask& other) = delete;
    CountingTask& operator=(CountingTask&& other)      = delete;
    ~CountingTask() override                           = default;

    void run() override { _numberOfRuns.fetch_add(1, std::memory_order_relaxed); }

  private:
    std::atomic<int>& _numberOfRuns;
  };

  class FlagSettingTask final : public tarch::tasking::Task {
  public:
    FlagSettingTask(
      std::atomic<int>&        numberOfRuns,
      std::atomic<bool>* const flagToSet,
      const int                sleepMilliseconds = 0
    ) :
      _numberOfRuns(numberOfRuns),
      _flagToSet(flagToSet),
      _sleepMilliseconds(sleepMilliseconds) {}

    FlagSettingTask(const FlagSettingTask& other)            = delete;
    FlagSettingTask(FlagSettingTask&& other)                 = delete;
    FlagSettingTask& operator=(const FlagSettingTask& other) = delete;
    FlagSettingTask& operator=(FlagSettingTask&& other)      = delete;
    ~FlagSettingTask() override                              = default;

    void run() override {
      _numberOfRuns.fetch_add(1, std::memory_order_relaxed);
      if (_sleepMilliseconds > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(_sleepMilliseconds));
      }
      if (_flagToSet != nullptr) {
        _flagToSet->store(true, std::memory_order_release);
      }
    }

  private:
    std::atomic<int>&        _numberOfRuns;
    std::atomic<bool>* const _flagToSet;
    const int                _sleepMilliseconds;
  };

  class FlagCheckingTask final : public tarch::tasking::Task {
  public:
    FlagCheckingTask(
      std::atomic<int>&              numberOfRuns,
      std::atomic<int>&              numberOfDependencyViolations,
      const std::atomic<bool>* const flags,
      const int                      numberOfFlags,
      std::atomic<bool>* const       flagToSet         = nullptr,
      const int                      sleepMilliseconds = 0
    ) :
      _numberOfRuns(numberOfRuns),
      _numberOfDependencyViolations(numberOfDependencyViolations),
      _flags(flags),
      _numberOfFlags(numberOfFlags),
      _flagToSet(flagToSet),
      _sleepMilliseconds(sleepMilliseconds) {}

    FlagCheckingTask(const FlagCheckingTask& other)            = delete;
    FlagCheckingTask(FlagCheckingTask&& other)                 = delete;
    FlagCheckingTask& operator=(const FlagCheckingTask& other) = delete;
    FlagCheckingTask& operator=(FlagCheckingTask&& other)      = delete;
    ~FlagCheckingTask() override                               = default;

    void run() override {
      for (int flagIndex = 0; flagIndex < _numberOfFlags; ++flagIndex) {
        if (not _flags[flagIndex].load(std::memory_order_acquire)) {
          _numberOfDependencyViolations.fetch_add(1, std::memory_order_relaxed);
        }
      }
      if (_sleepMilliseconds > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(_sleepMilliseconds));
      }
      _numberOfRuns.fetch_add(1, std::memory_order_relaxed);
      if (_flagToSet != nullptr) {
        _flagToSet->store(true, std::memory_order_release);
      }
    }

  private:
    std::atomic<int>&              _numberOfRuns;
    std::atomic<int>&              _numberOfDependencyViolations;
    const std::atomic<bool>* const _flags;
    const int                      _numberOfFlags;
    std::atomic<bool>* const       _flagToSet;
    const int                      _sleepMilliseconds;
  };
} // namespace

UNIT_TEST("Every spawned task without in dependencies runs once") {
  GIVEN("A counter and one completion token for each of 64 counting tasks") {
    std::atomic<int>   numberOfRuns{0};
    std::vector<char>  completionTokens(NumberOfTasks);
    std::vector<void*> completionDependencies(NumberOfTasks);
    for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
      completionDependencies[taskIndex] = &completionTokens[taskIndex];
    }

    WHEN("The test spawns every task with its token as out dependency and waits for all tokens") {
      for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
        tarch::tasking::spawnTask(new CountingTask(numberOfRuns), {}, {completionDependencies[taskIndex]});
      }
      tarch::tasking::waitForDependencies(completionDependencies);

      THEN("The counter counts one run per task") { VALIDATE_EQUALS(numberOfRuns.load(), NumberOfTasks); }
    }
  }
}

UNIT_TEST("Every spawned functor task runs its functor once") {
  GIVEN("A counter and one completion token for each of 64 functor tasks") {
    std::atomic<int>   numberOfRuns{0};
    std::vector<char>  completionTokens(NumberOfTasks);
    std::vector<void*> completionDependencies(NumberOfTasks);
    for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
      completionDependencies[taskIndex] = &completionTokens[taskIndex];
    }

    WHEN("The test spawns every task with a functor that increments the counter and waits for all tokens") {
      for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
        tarch::tasking::spawnTask(
          new tarch::tasking::FunctorTask([&numberOfRuns]() { numberOfRuns.fetch_add(1, std::memory_order_relaxed); }),
          {},
          {completionDependencies[taskIndex]}
        );
      }
      tarch::tasking::waitForDependencies(completionDependencies);

      THEN("The counter counts one run per task") { VALIDATE_EQUALS(numberOfRuns.load(), NumberOfTasks); }
    }
  }
}

UNIT_TEST("A wait for the out dependency of a task returns after the task ran") {
  GIVEN("A counter and one completion token for each of 64 counting tasks") {
    std::atomic<int>  numberOfRuns{0};
    std::vector<char> completionTokens(NumberOfTasks);

    WHEN("The test spawns every task with its token as out dependency and waits for each token on its own") {
      for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
        tarch::tasking::spawnTask(new CountingTask(numberOfRuns), {}, {&completionTokens[taskIndex]});
      }
      for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
        tarch::tasking::waitForDependency(&completionTokens[taskIndex]);
      }

      THEN("The counter counts one run per task") { VALIDATE_EQUALS(numberOfRuns.load(), NumberOfTasks); }
    }
  }
}

UNIT_TEST("A consumer that depends on the out dependency of its producer runs after the producer") {
  GIVEN("Counters and the tokens and the flag of each of 64 producer and consumer pairs") {
    std::atomic<int>               numberOfProducerRuns{0};
    std::atomic<int>               numberOfConsumerRuns{0};
    std::atomic<int>               numberOfDependencyViolations{0};
    std::vector<char>              producerDependencies(NumberOfTasks);
    std::vector<char>              consumerDependencies(NumberOfTasks);
    std::vector<std::atomic<bool>> produced(NumberOfTasks);

    WHEN("The test spawns and awaits per pair a delayed producer that sets the flag and a consumer of that flag") {
      for (int taskIndex = 0; taskIndex < NumberOfTasks; ++taskIndex) {
        produced[taskIndex].store(false, std::memory_order_relaxed);

        tarch::tasking::spawnTask(
          new FlagSettingTask(numberOfProducerRuns, &produced[taskIndex], ShortDelayMilliseconds),
          {},
          {&producerDependencies[taskIndex]}
        );
        tarch::tasking::spawnTask(
          new FlagCheckingTask(numberOfConsumerRuns, numberOfDependencyViolations, &produced[taskIndex], 1),
          {&producerDependencies[taskIndex]},
          {&consumerDependencies[taskIndex]}
        );
      }
      for (int taskIndex = 0; taskIndex < NumberOfTasks; taskIndex++) {
        tarch::tasking::waitForDependency(&consumerDependencies[taskIndex]);
      }

      THEN("Every producer and every consumer ran once and every consumer ran after its producer") {
        VALIDATE_EQUALS(numberOfProducerRuns.load(), NumberOfTasks);
        VALIDATE_EQUALS(numberOfConsumerRuns.load(), NumberOfTasks);
        VALIDATE_EQUALS(numberOfDependencyViolations.load(), 0);
      }
    }
  }
}

UNIT_TEST("A join with three in dependencies runs after its three producers and before its two sinks") {
  GIVEN("Counters, the flags of three producers and a join and the tokens of these tasks and of two sinks") {
    std::atomic<int>                 numberOfProducerRuns{0};
    std::atomic<int>                 numberOfJoinRuns{0};
    std::atomic<int>                 numberOfSinkRuns{0};
    std::atomic<int>                 numberOfDependencyViolations{0};
    std::vector<char>                producerTokens(3);
    char                             joinToken{0};
    std::vector<char>                sinkTokens(2);
    std::array<std::atomic<bool>, 3> produced{};
    std::atomic<bool>                joined{false};
    for (auto& flag : produced) {
      flag.store(false, std::memory_order_relaxed);
    }

    WHEN("The test spawns three delayed producers, a join over them and two sinks of the join and waits") {
      for (std::size_t producerIndex = 0; producerIndex < produced.size(); ++producerIndex) {
        tarch::tasking::spawnTask(
          new FlagSettingTask(numberOfProducerRuns, &produced[producerIndex], ShortDelayMilliseconds),
          {},
          {&producerTokens[producerIndex]}
        );
      }

      tarch::tasking::spawnTask(
        new FlagCheckingTask(
          numberOfJoinRuns,
          numberOfDependencyViolations,
          produced.data(),
          static_cast<int>(produced.size()),
          &joined,
          LongDelayMilliseconds
        ),
        {&producerTokens[0], &producerTokens[1], &producerTokens[2]},
        {&joinToken}
      );

      tarch::tasking::spawnTask(
        new FlagCheckingTask(numberOfSinkRuns, numberOfDependencyViolations, &joined, 1),
        {&joinToken},
        {&sinkTokens[0]}
      );
      tarch::tasking::spawnTask(
        new FlagCheckingTask(numberOfSinkRuns, numberOfDependencyViolations, &joined, 1),
        {&joinToken},
        {&sinkTokens[1]}
      );

      tarch::tasking::waitForDependency(&sinkTokens[0]);
      tarch::tasking::waitForDependency(&sinkTokens[1]);

      THEN("Three producers, one join and two sinks ran and every task ran after the tasks it depends on") {
        VALIDATE_EQUALS(numberOfProducerRuns.load(), 3);
        VALIDATE_EQUALS(numberOfJoinRuns.load(), 1);
        VALIDATE_EQUALS(numberOfSinkRuns.load(), 2);
        VALIDATE_EQUALS(numberOfDependencyViolations.load(), 0);
      }
    }
  }
}

UNIT_TEST("A spawn ignores null and duplicate dependencies") {
  GIVEN("Counters, a producer token, a consumer token and the flag of the producer") {
    std::atomic<int>  numberOfProducerRuns{0};
    std::atomic<int>  numberOfConsumerRuns{0};
    std::atomic<int>  numberOfDependencyViolations{0};
    char              producerToken{0};
    char              consumerToken{0};
    std::atomic<bool> produced{false};

    WHEN("The test spawns a delayed producer and a consumer with duplicate and null dependencies and waits") {
      tarch::tasking::spawnTask(
        new FlagSettingTask(numberOfProducerRuns, &produced, ShortDelayMilliseconds),
        {},
        {&producerToken}
      );

      tarch::tasking::spawnTask(
        new FlagCheckingTask(numberOfConsumerRuns, numberOfDependencyViolations, &produced, 1),
        {&producerToken, nullptr, &producerToken},
        {&consumerToken, &consumerToken, nullptr}
      );

      tarch::tasking::waitForDependency(&consumerToken);

      THEN("The producer and the consumer ran once each, the consumer after the producer") {
        VALIDATE_EQUALS(numberOfProducerRuns.load(), 1);
        VALIDATE_EQUALS(numberOfConsumerRuns.load(), 1);
        VALIDATE_EQUALS(numberOfDependencyViolations.load(), 0);
      }
    }
  }
}

UNIT_TEST("A producer with 32 out dependencies runs before every consumer of one of them") {
  GIVEN("Counters, the flag of the producer and 32 out tokens, consumer tokens and consumer flags") {
    std::atomic<int>               numberOfProducerRuns{0};
    std::atomic<int>               numberOfConsumerRuns{0};
    std::atomic<int>               numberOfDependencyViolations{0};
    std::atomic<bool>              produced{false};
    std::vector<char>              outTokens(NumberOfDependencies);
    std::vector<char>              consumerTokens(NumberOfDependencies);
    std::vector<std::atomic<bool>> consumed(NumberOfDependencies);
    std::vector<void*>             outDependencies;
    outDependencies.reserve(outTokens.size());
    for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
      consumed[dependencyIndex].store(false, std::memory_order_relaxed);
      outDependencies.push_back(&outTokens[dependencyIndex]);
    }

    WHEN("The test spawns a delayed producer with every out token and one consumer per out token and waits") {
      std::vector<void*> consumerDependencies;
      consumerDependencies.reserve(consumerTokens.size());

      tarch::tasking::spawnTask(
        new FlagSettingTask(numberOfProducerRuns, &produced, LongDelayMilliseconds),
        std::span<void* const>(),
        std::span<void* const>(outDependencies.data(), outDependencies.size())
      );

      for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
        tarch::tasking::spawnTask(
          new FlagCheckingTask(
            numberOfConsumerRuns,
            numberOfDependencyViolations,
            &produced,
            1,
            &consumed[dependencyIndex]
          ),
          {&outTokens[dependencyIndex]},
          {&consumerTokens[dependencyIndex]}
        );
        consumerDependencies.push_back(&consumerTokens[dependencyIndex]);
      }

      tarch::tasking::waitForDependencies(consumerDependencies);

      THEN("The producer ran once, every consumer ran once after it and every consumer set its flag") {
        for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
          VALIDATE(consumed[dependencyIndex].load(std::memory_order_acquire));
        }
        VALIDATE(produced.load(std::memory_order_acquire));
        VALIDATE_EQUALS(numberOfProducerRuns.load(), 1);
        VALIDATE_EQUALS(numberOfConsumerRuns.load(), NumberOfDependencies);
        VALIDATE_EQUALS(numberOfDependencyViolations.load(), 0);
      }
    }
  }
}

UNIT_TEST("A consumer with 32 in dependencies runs after all its producers whichever producer the test delays") {
  GIVEN("32 rounds that each delay a different producer") {
    constexpr int NumberOfRounds = NumberOfDependencies;

    WHEN("Every round spawns 32 producers and a consumer over all of them and waits for the consumer") {
      std::vector<int> numberOfProducerRunsOfRound;
      std::vector<int> numberOfConsumerRunsOfRound;
      std::vector<int> numberOfDependencyViolationsOfRound;
      for (int delayedProducerIndex = 0; delayedProducerIndex < NumberOfRounds; ++delayedProducerIndex) {
        std::atomic<int> numberOfProducerRuns{0};
        std::atomic<int> numberOfConsumerRuns{0};
        std::atomic<int> numberOfDependencyViolations{0};

        std::vector<char>              producerTokens(NumberOfDependencies);
        std::vector<std::atomic<bool>> produced(NumberOfDependencies);
        char                           consumerToken{0};

        std::vector<void*> inDependencies;
        void* const        consumerDependency = &consumerToken;
        inDependencies.reserve(producerTokens.size());

        for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
          produced[dependencyIndex].store(false, std::memory_order_relaxed);
          tarch::tasking::spawnTask(
            new FlagSettingTask(
              numberOfProducerRuns,
              &produced[dependencyIndex],
              dependencyIndex == delayedProducerIndex ? LongDelayMilliseconds : 0
            ),
            {},
            {&producerTokens[dependencyIndex]}
          );
          inDependencies.push_back(&producerTokens[dependencyIndex]);
        }

        tarch::tasking::spawnTask(
          new FlagCheckingTask(
            numberOfConsumerRuns,
            numberOfDependencyViolations,
            produced.data(),
            NumberOfDependencies
          ),
          std::span<void* const>(inDependencies.data(), inDependencies.size()),
          std::span<void* const>(&consumerDependency, 1)
        );

        tarch::tasking::waitForDependency(&consumerToken);

        numberOfProducerRunsOfRound.push_back(numberOfProducerRuns.load());
        numberOfConsumerRunsOfRound.push_back(numberOfConsumerRuns.load());
        numberOfDependencyViolationsOfRound.push_back(numberOfDependencyViolations.load());
      }

      THEN("In every round every producer and the consumer ran once and the consumer ran after all producers") {
        for (int round = 0; round < static_cast<int>(numberOfProducerRunsOfRound.size()); round++) {
          VALIDATE_EQUALS(numberOfProducerRunsOfRound[round], NumberOfDependencies, round);
          VALIDATE_EQUALS(numberOfConsumerRunsOfRound[round], 1, round);
          VALIDATE_EQUALS(numberOfDependencyViolationsOfRound[round], 0, round);
        }
      }
    }
  }
}

UNIT_TEST("A join with 32 in and 32 out dependencies runs after all its producers and before all its sinks") {
  GIVEN("Counters, the flags of 32 producers, 32 sinks and a join and 32 producer, sink and completion tokens") {
    std::atomic<int>               numberOfProducerRuns{0};
    std::atomic<int>               numberOfJoinRuns{0};
    std::atomic<int>               numberOfSinkRuns{0};
    std::atomic<int>               numberOfDependencyViolations{0};
    std::vector<char>              producerTokens(NumberOfDependencies);
    std::vector<std::atomic<bool>> produced(NumberOfDependencies);
    std::vector<char>              sinkTokens(NumberOfDependencies);
    std::vector<std::atomic<bool>> sinkFlags(NumberOfDependencies);
    std::vector<char>              completionTokens(NumberOfDependencies);
    std::atomic<bool>              joined{false};

    WHEN("The test spawns and awaits 32 delayed producers, a delayed join over them and one sink per join output") {
      std::vector<void*> inDependencies;
      std::vector<void*> outDependencies;
      std::vector<void*> completionDependencies;
      inDependencies.reserve(producerTokens.size());
      outDependencies.reserve(sinkTokens.size());
      completionDependencies.reserve(completionTokens.size());

      for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
        produced[dependencyIndex].store(false, std::memory_order_relaxed);
        sinkFlags[dependencyIndex].store(false, std::memory_order_relaxed);
        tarch::tasking::spawnTask(
          new FlagSettingTask(numberOfProducerRuns, &produced[dependencyIndex], ShortDelayMilliseconds),
          {},
          {&producerTokens[dependencyIndex]}
        );
        inDependencies.push_back(&producerTokens[dependencyIndex]);
        outDependencies.push_back(&sinkTokens[dependencyIndex]);
      }

      tarch::tasking::spawnTask(
        new FlagCheckingTask(
          numberOfJoinRuns,
          numberOfDependencyViolations,
          produced.data(),
          NumberOfDependencies,
          &joined,
          LongDelayMilliseconds
        ),
        std::span<void* const>(inDependencies.data(), inDependencies.size()),
        std::span<void* const>(outDependencies.data(), outDependencies.size())
      );

      for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
        tarch::tasking::spawnTask(
          new FlagCheckingTask(numberOfSinkRuns, numberOfDependencyViolations, &joined, 1, &sinkFlags[dependencyIndex]),
          {&sinkTokens[dependencyIndex]},
          {&completionTokens[dependencyIndex]}
        );
        completionDependencies.push_back(&completionTokens[dependencyIndex]);
      }

      tarch::tasking::waitForDependencies(completionDependencies);

      THEN("Every producer and every sink ran once and the join ran once after all producers and before all sinks") {
        for (int dependencyIndex = 0; dependencyIndex < NumberOfDependencies; ++dependencyIndex) {
          VALIDATE(sinkFlags[dependencyIndex].load(std::memory_order_acquire));
        }
        VALIDATE(joined.load(std::memory_order_acquire));
        VALIDATE_EQUALS(numberOfProducerRuns.load(), NumberOfDependencies);
        VALIDATE_EQUALS(numberOfJoinRuns.load(), 1);
        VALIDATE_EQUALS(numberOfSinkRuns.load(), NumberOfDependencies);
        VALIDATE_EQUALS(numberOfDependencyViolations.load(), 0);
      }
    }
  }
}

UNIT_TEST("A wait for several dependencies returns after every producer of them finished") {
  GIVEN("One token and one produced flag for each of eight producers") {
    constexpr int                                    NumberOfProducers = 8;
    std::array<std::atomic<bool>, NumberOfProducers> produced{};
    std::vector<char>                                tokens(NumberOfProducers);

    WHEN("The test spawns eight delayed producers that set their flag and waits for all tokens at once") {
      for (int producerIndex = 0; producerIndex < NumberOfProducers; producerIndex++) {
        tarch::tasking::spawnTask(
          new tarch::tasking::FunctorTask([&produced, producerIndex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(ShortDelayMilliseconds));
            produced[producerIndex].store(true, std::memory_order_release);
          }),
          {},
          {&tokens[producerIndex]}
        );
      }

      std::vector<void*> dependencies;
      for (auto& token : tokens) {
        dependencies.push_back(&token);
      }
      tarch::tasking::waitForDependencies(std::span<void* const>(dependencies.data(), dependencies.size()));

      THEN("Every producer set its flag") {
        for (int producerIndex = 0; producerIndex < NumberOfProducers; producerIndex++) {
          VALIDATE(produced[producerIndex].load(std::memory_order_acquire));
        }
      }
    }
  }
}

UNIT_TEST("Producers and their consumer keep their order in every sweep that reuses the same dependency addresses") {
  GIVEN("Counters, eight producer tokens and flags and a consumer token") {
    constexpr int ProducersPerSweep = 8;

    std::atomic<int>               numberOfProducerRuns{0};
    std::atomic<int>               numberOfConsumerRuns{0};
    std::atomic<int>               numberOfDependencyViolations{0};
    std::vector<char>              producerTokens(ProducersPerSweep);
    char                           consumerToken{0};
    std::vector<std::atomic<bool>> produced(ProducersPerSweep);
    std::vector<void*>             producerTokenAddresses(ProducersPerSweep);
    for (int taskIndex = 0; taskIndex < ProducersPerSweep; taskIndex++) {
      producerTokenAddresses[taskIndex] = &producerTokens[taskIndex];
    }

    WHEN("400 sweeps each spawn eight producers and a consumer over all of them and wait for every token") {
      constexpr int NumberOfSweeps = 400;

      std::vector<int> numberOfProducerRunsAfterSweep;
      std::vector<int> numberOfConsumerRunsAfterSweep;
      std::vector<int> numberOfDependencyViolationsAfterSweep;
      for (int sweep = 0; sweep < NumberOfSweeps; sweep++) {
        for (int taskIndex = 0; taskIndex < ProducersPerSweep; taskIndex++) {
          produced[taskIndex].store(false, std::memory_order_relaxed);
        }

        for (int taskIndex = 0; taskIndex < ProducersPerSweep; taskIndex++) {
          tarch::tasking::spawnTask(
            new FlagSettingTask(numberOfProducerRuns, &produced[taskIndex]),
            {},
            {&producerTokens[taskIndex]}
          );
        }
        const std::array<void*, 1> consumerTokenAddress{&consumerToken};
        tarch::tasking::spawnTask(
          new FlagCheckingTask(
            numberOfConsumerRuns,
            numberOfDependencyViolations,
            produced.data(),
            ProducersPerSweep,
            nullptr
          ),
          producerTokenAddresses,
          consumerTokenAddress
        );

        tarch::tasking::waitForDependencies(producerTokenAddresses);
        tarch::tasking::waitForDependency(&consumerToken);

        numberOfProducerRunsAfterSweep.push_back(numberOfProducerRuns.load());
        numberOfConsumerRunsAfterSweep.push_back(numberOfConsumerRuns.load());
        numberOfDependencyViolationsAfterSweep.push_back(numberOfDependencyViolations.load());
      }

      THEN("Every sweep adds one run of every producer and of the consumer and the consumer runs last") {
        for (int sweep = 0; sweep < static_cast<int>(numberOfProducerRunsAfterSweep.size()); sweep++) {
          VALIDATE_EQUALS(numberOfProducerRunsAfterSweep[sweep], (sweep + 1) * ProducersPerSweep, sweep);
          VALIDATE_EQUALS(numberOfConsumerRunsAfterSweep[sweep], sweep + 1, sweep);
          VALIDATE_EQUALS(numberOfDependencyViolationsAfterSweep[sweep], 0, sweep);
        }
      }
    }
  }
}

UNIT_TEST("A task that spawns tasks waits for them before it returns") {
  GIVEN("Counters of the inner and the outer runs and one token for each of eight outer tasks") {
    constexpr int NumberOfOuterTasks = 8;

    std::atomic<int>   numberOfInnerRuns{0};
    std::atomic<int>   numberOfOuterRuns{0};
    std::vector<char>  outerTokens(NumberOfOuterTasks);
    std::vector<void*> outerTokenAddresses(NumberOfOuterTasks);
    for (int outerIndex = 0; outerIndex < NumberOfOuterTasks; outerIndex++) {
      outerTokenAddresses[outerIndex] = &outerTokens[outerIndex];
    }

    WHEN("Eight outer tasks each spawn four inner tasks and wait for them and the caller waits for the outer tasks") {
      constexpr int InnerTasksPerOuterTask = 4;

      for (int outerIndex = 0; outerIndex < NumberOfOuterTasks; outerIndex++) {
        tarch::tasking::spawnTask(
          new tarch::tasking::FunctorTask([&numberOfInnerRuns, &numberOfOuterRuns]() {
            std::vector<char>  innerTokens(InnerTasksPerOuterTask);
            std::vector<void*> innerTokenAddresses(InnerTasksPerOuterTask);
            for (int innerIndex = 0; innerIndex < InnerTasksPerOuterTask; innerIndex++) {
              innerTokenAddresses[innerIndex] = &innerTokens[innerIndex];
            }
            for (int innerIndex = 0; innerIndex < InnerTasksPerOuterTask; innerIndex++) {
              tarch::tasking::spawnTask(
                new tarch::tasking::FunctorTask([&numberOfInnerRuns]() {
                  numberOfInnerRuns.fetch_add(1, std::memory_order_relaxed);
                }),
                {},
                {&innerTokens[innerIndex]}
              );
            }
            tarch::tasking::waitForDependencies(innerTokenAddresses);
            numberOfOuterRuns.fetch_add(1, std::memory_order_relaxed);
          }),
          {},
          {&outerTokens[outerIndex]}
        );
      }
      tarch::tasking::waitForDependencies(outerTokenAddresses);

      THEN("Every outer task and every inner task ran once") {
        VALIDATE_EQUALS(numberOfOuterRuns.load(), NumberOfOuterTasks);
        VALIDATE_EQUALS(numberOfInnerRuns.load(), NumberOfOuterTasks * InnerTasksPerOuterTask);
      }
    }
  }
}
