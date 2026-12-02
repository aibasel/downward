#ifndef EVALUATOR_H
#define EVALUATOR_H

#include "component.h"
#include "evaluation_result.h"

#include "utils/logging.h"

#include <set>

class EvaluationContext;
class State;

namespace plugins {
class Options;
}

class Evaluator : public components::TaskSpecificComponent {
    const std::string description;
    const bool use_for_reporting_minima;
    const bool use_for_boosting;
    const bool use_for_counting_evaluations;
protected:
    mutable utils::LogProxy log;
public:
    Evaluator(
        const std::shared_ptr<AbstractTask> &task,
        bool use_for_reporting_minima, bool use_for_boosting,
        bool use_for_counting_evaluations, const std::string &description,
        utils::Verbosity verbosity);

    /*
      Returns true only if all states with infinite evaluator value
      are unsolvable.

      The default implementation returns true.
    */
    virtual bool is_safe() const;

    /*
      uses_g should return true if the value computed by this evaluator may
      depend on the g-value of the evaluation context (e.g., GEvaluator, or
      any evaluator that combines one). It is used to decide whether finding
      a cheaper path to an already open node can change its priority, i.e.,
      whether the node must be reinserted into the open list.

      Note that this is different from being path-dependent
      (get_path_dependent_evaluators), which concerns evaluators that need
      notifications of state transitions.

      The default implementation returns false. Evaluators whose value
      depends on g, or that combine evaluators which do, must override it.
    */
    virtual bool uses_g() const;

    /*
      get_path_dependent_evaluators should insert all path-dependent
      evaluators that this evaluator directly or indirectly depends on
      into the result set, including itself if necessary.

      The two notify methods below will be called for these and only
      these evaluators. In other words, "path-dependent" for our
      purposes means "needs to be notified of the initial state and
      state transitions".
    */
    virtual void get_path_dependent_evaluators(
        std::set<Evaluator *> &evals) = 0;

    virtual void notify_initial_state(const State & /*initial_state*/) {
    }

    virtual void notify_state_transition(
        const State & /*parent_state*/, OperatorID /*op_id*/,
        const State & /*state*/) {
    }

    /*
      compute_result should compute the estimate and possibly
      preferred operators for the given evaluation context and return
      them as an EvaluationResult instance.

      It should not add the result to the evaluation context -- this
      is done automatically elsewhere.

      The passed-in evaluation context is not const because this
      evaluator might depend on other evaluators, in which case their
      results will be stored in the evaluation context as a side
      effect (to make sure they are only computed once).

      TODO: We should make sure that evaluators don't directly call
      compute_result for their subevaluators, as this could circumvent
      the caching mechanism provided by the EvaluationContext. The
      compute_result method should only be called by
      EvaluationContext. We need to think of a clean way to achieve
      this.
    */
    virtual EvaluationResult compute_result(
        EvaluationContext &eval_context) = 0;

    void report_value_for_initial_state(const EvaluationResult &result) const;
    void report_new_minimum_value(const EvaluationResult &result) const;

    const std::string &get_description() const;
    bool is_used_for_reporting_minima() const;
    bool is_used_for_boosting() const;
    bool is_used_for_counting_evaluations() const;

    virtual bool does_cache_estimates() const;
    virtual bool is_estimate_cached(const State &state) const;
    /*
      Calling get_cached_estimate is only allowed if an estimate for
      the given state is cached, i.e., is_estimate_cached returns true.
    */
    virtual int get_cached_estimate(const State &state) const;
};

using TaskIndependentEvaluator =
    components::TaskIndependentComponent<Evaluator>;

extern void add_evaluator_options_to_feature(
    plugins::Feature &feature, const std::string &description);

extern std::tuple<std::string, utils::Verbosity>
get_evaluator_arguments_from_options(const plugins::Options &opts);
#endif
