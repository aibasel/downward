#ifndef SEARCH_ALGORITHMS_EAGER_SEARCH_H
#define SEARCH_ALGORITHMS_EAGER_SEARCH_H

#include "../evaluator.h"
#include "../open_list.h"
#include "../search_algorithm.h"

#include <memory>
#include <optional>
#include <vector>

class Evaluator;
class PruningMethod;
class OpenListFactory;

namespace plugins {
class Feature;
}

namespace eager_search {
/*
  Whether to reinsert an open node into the open list when a cheaper path to it
  is found (the parent pointer and g-value are always updated).
    AUTO:   reinsert iff the open list depends on g or there are path-dependent
            evaluators.
    ALWAYS: always reinsert (required for optimality of A* and WA*).
    NEVER:  never reinsert (the behavior of Fast Downward before 24.06).
  This is orthogonal to reopen_closed, which concerns closed nodes.
*/
enum class ReinsertOnNewG {
    AUTO,
    ALWAYS,
    NEVER,
};

class EagerSearch : public SearchAlgorithm {
    const bool reopen_closed_nodes;
    const ReinsertOnNewG reinsert_on_new_g_mode;
    bool reinsert_on_new_g; // resolved from the mode in initialize()

    std::unique_ptr<StateOpenList> open_list;
    std::shared_ptr<Evaluator> f_evaluator;

    std::vector<Evaluator *> path_dependent_evaluators;
    std::vector<std::shared_ptr<Evaluator>> preferred_operator_evaluators;
    std::shared_ptr<Evaluator> lazy_evaluator;

    std::shared_ptr<PruningMethod> pruning_method;

    void start_f_value_statistics(EvaluationContext &eval_context);
    void update_f_value_statistics(EvaluationContext &eval_context);
    void reward_progress();

    std::optional<SearchNode> get_next_node_to_expand();
    void collect_preferred_operators_for_node(
        const SearchNode &node,
        ordered_set::OrderedSet<OperatorID> &preferred_operators);
    SearchStatus expand(const SearchNode &node);
    void generate_successors(const SearchNode &node);

protected:
    virtual void initialize() override;
    virtual SearchStatus step() override;

public:
    EagerSearch(
        const std::shared_ptr<AbstractTask> &task,
        const std::shared_ptr<OpenListFactory> &open, bool reopen_closed,
        const std::shared_ptr<Evaluator> &f_eval,
        const std::vector<std::shared_ptr<Evaluator>> &preferred,
        const std::shared_ptr<PruningMethod> &pruning,
        const std::shared_ptr<Evaluator> &lazy_evaluator,
        ReinsertOnNewG reinsert_on_new_g_mode, OperatorCost cost_type,
        int bound, double max_time, const std::string &description,
        utils::Verbosity verbosity);

    virtual void print_statistics() const override;

    void dump_search_space() const;
    virtual bool is_complete_within_bound() const override;
};

extern void add_eager_search_options_to_feature(
    plugins::Feature &feature, const std::string &description);
extern std::tuple<
    std::shared_ptr<TaskIndependentPruningMethod>,
    std::shared_ptr<TaskIndependentEvaluator>, ReinsertOnNewG, OperatorCost,
    int, double, std::string, utils::Verbosity>
get_eager_search_arguments_from_options(const plugins::Options &opts);
}

#endif
