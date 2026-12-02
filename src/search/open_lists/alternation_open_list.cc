#include "alternation_open_list.h"

#include "../open_list.h"

#include "../plugins/plugin.h"
#include "../utils/component_errors.h"
#include "../utils/markup.h"
#include "../utils/system.h"

#include <cassert>
#include <memory>
#include <ranges>
#include <vector>

using namespace std;
using utils::ExitCode;

namespace alternation_open_list {
template<class Entry>
class AlternationOpenList : public OpenList<Entry> {
    vector<unique_ptr<OpenList<Entry>>> open_lists;
    vector<int> priorities;

    const int boost_amount;
protected:
    virtual void do_insertion(
        EvaluationContext &eval_context, const Entry &entry) override;

public:
    AlternationOpenList(
        const vector<shared_ptr<OpenListFactory>> &sublists, int boost);

    virtual Entry remove_min() override;
    virtual bool empty() const override;
    virtual void clear() override;
    virtual void boost_preferred() override;
    virtual void get_path_dependent_evaluators(
        set<Evaluator *> &evals) override;
    virtual bool uses_g() const override {
        for (const auto &sublist : open_lists)
            if (sublist->uses_g())
                return true;
        return false;
    }
    virtual bool is_dead_end(EvaluationContext &eval_context) const override;
    virtual bool is_reliable_dead_end(
        EvaluationContext &eval_context) const override;
    virtual bool is_safe() const override;
};

template<class Entry>
AlternationOpenList<Entry>::AlternationOpenList(
    const vector<shared_ptr<OpenListFactory>> &sublists, int boost)
    : boost_amount(boost) {
    vector<shared_ptr<OpenListFactory>> open_list_factories(sublists);
    open_lists.reserve(open_list_factories.size());
    for (const auto &factory : open_list_factories)
        open_lists.push_back(factory->create_open_list<Entry>());

    priorities.resize(open_lists.size(), 0);
}

template<class Entry>
void AlternationOpenList<Entry>::do_insertion(
    EvaluationContext &eval_context, const Entry &entry) {
    for (const auto &sublist : open_lists)
        sublist->insert(eval_context, entry);
}

template<class Entry>
Entry AlternationOpenList<Entry>::remove_min() {
    int best = -1;
    for (size_t i = 0; i < open_lists.size(); ++i) {
        if (!open_lists[i]->empty() &&
            (best == -1 || priorities[i] < priorities[best])) {
            best = i;
        }
    }
    assert(best != -1);
    const auto &best_list = open_lists[best];
    assert(!best_list->empty());
    ++priorities[best];
    return best_list->remove_min();
}

template<class Entry>
bool AlternationOpenList<Entry>::empty() const {
    for (const auto &sublist : open_lists)
        if (!sublist->empty())
            return false;
    return true;
}

template<class Entry>
void AlternationOpenList<Entry>::clear() {
    for (const auto &sublist : open_lists)
        sublist->clear();
}

template<class Entry>
void AlternationOpenList<Entry>::boost_preferred() {
    for (size_t i = 0; i < open_lists.size(); ++i)
        if (open_lists[i]->only_contains_preferred_entries())
            priorities[i] -= boost_amount;
}

template<class Entry>
void AlternationOpenList<Entry>::get_path_dependent_evaluators(
    set<Evaluator *> &evals) {
    for (const auto &sublist : open_lists)
        sublist->get_path_dependent_evaluators(evals);
}

template<class Entry>
bool AlternationOpenList<Entry>::is_dead_end(
    EvaluationContext &eval_context) const {
    // If one sublist is sure we have a dead end, return true.
    if (is_reliable_dead_end(eval_context))
        return true;
    // Otherwise, return true if all sublists agree this is a dead-end.
    for (const auto &sublist : open_lists)
        if (!sublist->is_dead_end(eval_context))
            return false;
    return true;
}

template<class Entry>
bool AlternationOpenList<Entry>::is_reliable_dead_end(
    EvaluationContext &eval_context) const {
    for (const auto &sublist : open_lists)
        if (sublist->is_reliable_dead_end(eval_context))
            return true;
    return false;
}

template<class Entry>
bool AlternationOpenList<Entry>::is_safe() const {
    auto is_sublist_safe = [](const auto &sublist) {
        return sublist->is_safe();
    };
    /*
      Since each state inserted into an AlternationOpenList is inserted into
      each sub-list, one safe sub-list is sufficient.
    */
    return ranges::any_of(open_lists, is_sublist_safe);
}

AlternationOpenListFactory::AlternationOpenListFactory(
    const shared_ptr<AbstractTask> &task,
    const vector<shared_ptr<OpenListFactory>> &sublists, int boost)
    : OpenListFactory(task), sublists(sublists), boost(boost) {
    utils::verify_list_not_empty(sublists, "sublists");
}

unique_ptr<StateOpenList> AlternationOpenListFactory::create_state_open_list() {
    return make_unique<AlternationOpenList<StateOpenListEntry>>(
        sublists, boost);
}

unique_ptr<EdgeOpenList> AlternationOpenListFactory::create_edge_open_list() {
    return make_unique<AlternationOpenList<EdgeOpenListEntry>>(sublists, boost);
}

class AlternationOpenListFeature
    : public plugins::TypedFeature<TaskIndependentOpenListFactory> {
public:
    AlternationOpenListFeature() : TypedFeature("alt") {
        document_title("Alternation open list");
        document_note(
            "Reference",
            "The idea of alternating between heuristic queues is described in "
            "the following article:" +
                utils::format_journal_reference(
                    {"Malte Helmert"}, "The Fast Downward Planning System",
                    "https://doi.org/10.1613/jair.1705",
                    "Journal of Artificial Intelligence Research", "26",
                    "191-246", "2006") +
                "It is discussed in more detail in the following paper:" +
                utils::format_conference_reference(
                    {"Gabriele Röger", "Malte Helmert"},
                    "The More, the Merrier: Combining Heuristic Estimators "
                    "for Satisficing Planning",
                    "https://doi.org/10.1609/icaps.v20i1.13435",
                    "Proceedings of the 20th International Conference on "
                    "Automated Planning and Scheduling (ICAPS 2010)",
                    "246-249", "AAAI Press", "2010"));
        document_synopsis("Alternates between several open lists.");
        add_list_option<shared_ptr<TaskIndependentOpenListFactory>>(
            "sublists", "open lists between which this one alternates");
        add_option<int>(
            "boost",
            "boost value for contained open lists that are restricted "
            "to preferred successors",
            "0");
    }

    virtual shared_ptr<TaskIndependentOpenListFactory> create_component(
        const plugins::Options &opts) const override {
        return components::make_auto_task_independent_component<
            AlternationOpenListFactory, OpenListFactory>(
            opts.get_list<shared_ptr<TaskIndependentOpenListFactory>>(
                "sublists"),
            opts.get<int>("boost"));
    }
};

static plugins::FeaturePlugin<AlternationOpenListFeature> _plugin;
}
