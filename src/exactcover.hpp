#ifndef EXACTCOVER_HPP
#define EXACTCOVER_HPP

#include "scratch.hpp"

#include <algorithm>
#include <climits>

// Exact cover, by Algorithm X with dancing links (Knuth, The Art of Computer Programming,
// volume 4B, section 7.2.2.1).
//
// A problem has items and options, and an option is a set of items. A solution is a set
// of options that has every primary item exactly once and every secondary item at most
// once. To fill a board with pieces, for example, the items are the cells and the pieces,
// and an option is a piece at one place on the board: the piece and the cells it covers.
//     ExactCover problem{ 4, 1 };     // items 0 to 3 are primary, and item 4 is secondary
//     problem.addOption({ 0, 1, 4 }); // option 0
//     problem.addOption({ 2, 3, 4 }); // option 1, which cannot go with option 0: item 4
//     problem.addOption({ 2, 3 });    // option 2
//     problem.solve([](const Array<int> &options) {
//         // called for each solution: here only once, with options 0 and 2 in some order
//         return true;                // false would stop the search
//     });
// Every solution is found, and each of them once. An option without a primary item never
// takes part, as nothing asks for it.
//
// The search takes the primary item with the fewest options left, tries each of them, and
// goes on with the items that are left. The options that still have an item are a doubly
// linked list. This takes a node x out of its list, and puts it back:
//     nodes[x.up].down = x.down, nodes[x.down].up = x.up
//     nodes[x.up].down = x,      nodes[x.down].up = x
// It can be put back because it keeps its own links while it is out. So undoing a choice
// is as cheap as making it.
//
// Each search changes a copy of the links, made once when it starts, and never the
// problem itself. So nobody sees a problem with some of its items covered, and it does not
// matter how a search ends.
class ExactCover {
public:
    explicit ExactCover(int primary, int secondary = 0);
    int addOption(const Array<int> &option); // returns the option's number, counting from 0
    int optionCount(void) const;
    // Calls visit(options) for each solution, with the numbers of its options, until it
    // returns false or there are no more. visit may throw, which ends the search, and may
    // use the problem: copy it, solve it, or add options to it for later searches.
    template <typename VISIT>
    void solve(VISIT visit);
    std::size_t choices(void) const; // the options that the last solve() tried; in visit, so far
private:
    struct Item {      // items[i + 1] is item i; items[0] heads the primary items left to cover
        int left;
        int right;
        int size;      // the options left that have the item
    };
    // nodes[k], for k from 1 to the number of items, heads the list of items[k]. After
    // these come the options, each a run of nodes, one for each of its items, with a
    // spacer before the first option and after every option.
    struct Node {
        int item;      // the place in `items`; for a spacer, minus the number of options before it
        int up;        // for a spacer, the first node of the option before it
        int down;      // for a spacer, the last node of the option after it
    };
    Array<Item> items;
    Array<Node> nodes;
    std::size_t choice_count;
    int fewestOptions(void) const;
    int optionOf(int node) const;
    void choose(int node);
    void takeBack(int node);
    void cover(int item);
    void uncover(int item);
    void hide(int node);
    void unhide(int node);
};

inline ExactCover::ExactCover(const int primary, const int secondary)
    : items{ }, nodes{ }, choice_count{ 0 }
{
    if (primary < 0 || secondary < 0)
        throw std::invalid_argument{ "ExactCover: a negative number of items" };
    if (secondary > INT_MAX - 2 - primary) // the nodes that every problem has are two more
        throw std::length_error{ "ExactCover: too many items" };

    const int count = primary + secondary;

    for (int i = 0; i <= count; i++) {
        items.push_back(Item{ i - 1, i + 1, 0 });
        nodes.push_back(Node{ i, i, i });
    }
    items[0].left = primary; // the primary items in a circle through items[0]
    items[primary].right = 0;
    for (int i = primary + 1; i <= count; i++) // a secondary item is in no circle: it need not be covered
        items[i].left = items[i].right = i;
    nodes.push_back(Node{ 0, 0, 0 });
}

inline int ExactCover::addOption(const Array<int> &option)
{
    const int number = optionCount();
    const int first = static_cast<int>(nodes.size()), count = static_cast<int>(items.size()) - 1;

    for (std::size_t k = 0; k < option.size(); k++) {
        if (option[k] < 0 || option[k] >= count)
            throw std::invalid_argument{ "ExactCover: an option with an item that does not exist" };
        for (std::size_t l = 0; l < k; l++)
            if (option[l] == option[k])
                throw std::invalid_argument{ "ExactCover: an option with the same item twice" };
    }
    if (option.empty())
        throw std::invalid_argument{ "ExactCover: an option without items" };

    const std::size_t size = nodes.size() + option.size() + 1;

    if (size > static_cast<std::size_t>(INT_MAX))
        throw std::length_error{ "ExactCover: too many options" };
    if (size > nodes.capacity()) // now, as nothing may fail once the lists begin to change
        nodes.reserve(std::max(size, 2 * nodes.capacity()));
    for (const int i : option) { // at the end of its item's list
        const int x = static_cast<int>(nodes.size()), head = i + 1;
        nodes.push_back(Node{ head, nodes[head].up, head });
        nodes[nodes[head].up].down = x;
        nodes[head].up = x;
        items[head].size++;
    }
    nodes[first - 1].down = static_cast<int>(nodes.size()) - 1;
    nodes.push_back(Node{ -(number + 1), first, 0 });
    return number;
}

inline int ExactCover::optionCount() const
{
    return -nodes.back().item;
}

inline std::size_t ExactCover::choices() const
{
    return choice_count;
}

// Algorithm X without recursion, so that a solution may have any number of options.
// `path` has a node for each item chosen so far, in the item's list: the option being
// tried, or the head of the list when none is.
template <typename VISIT>
void ExactCover::solve(VISIT visit)
{
    struct Count { // for choices(): right however the search ends, and if visit solved the problem too
        std::size_t &result;
        std::size_t tried;
        ~Count()
        {
            result = tried;
        }
    } count{ choice_count, 0 };
    ExactCover work{ *this };
    const int heads = static_cast<int>(items.size()); // the nodes below this one head lists
    Array<int> path{ }, chosen{ };                    // chosen: the options of the partial solution

    for (;;) {
        if (work.items[0].right != 0) { // a primary item is left to cover
            path.push_back(work.fewestOptions());
            work.cover(path.back());
        }
        else {
            choice_count = count.tried;
            if (!visit(static_cast<const Array<int> &>(chosen)))
                return;
        }
        for (;;) { // to the next option: of the last item or, if it has no more, of the one before
            if (path.empty())
                return;
            int &x = path.back();
            if (x >= heads) {
                work.takeBack(x);
                chosen.pop_back();
            }
            x = work.nodes[x].down;
            if (x >= heads) {
                count.tried++;
                chosen.push_back(work.optionOf(x));
                work.choose(x);
                break;
            }
            work.uncover(x);
            path.pop_back();
        }
    }
}

inline int ExactCover::fewestOptions() const // the first item of those with the fewest
{
    int best = items[0].right;

    for (int i = best; i != 0; i = items[i].right)
        if (items[i].size < items[best].size)
            best = i;
    return best;
}

inline int ExactCover::optionOf(int node) const
{
    while (nodes[node].item > 0)
        node++;
    return -nodes[node].item - 1;
}

// Covers the other items of the option that the node is in, going round it from the node.
inline void ExactCover::choose(const int node)
{
    for (int y = node + 1; y != node; ) {
        if (nodes[y].item <= 0)
            y = nodes[y].up;
        else
            cover(nodes[y++].item);
    }
}

inline void ExactCover::takeBack(const int node) // undoes choose(), last step first
{
    for (int y = node - 1; y != node; ) {
        if (nodes[y].item <= 0)
            y = nodes[y].down;
        else
            uncover(nodes[y--].item);
    }
}

// Takes the item off the list of those left to cover, and its options out of the lists of
// their other items: they can no longer be chosen.
inline void ExactCover::cover(const int item)
{
    for (int x = nodes[item].down; x != item; x = nodes[x].down)
        hide(x);
    items[items[item].left].right = items[item].right;
    items[items[item].right].left = items[item].left;
}

inline void ExactCover::uncover(const int item) // undoes cover(), last step first
{
    items[items[item].left].right = item;
    items[items[item].right].left = item;
    for (int x = nodes[item].up; x != item; x = nodes[x].up)
        unhide(x);
}

inline void ExactCover::hide(const int node)
{
    for (int y = node + 1; y != node; ) {
        const Node &other = nodes[y];
        if (other.item <= 0)
            y = other.up;
        else {
            nodes[other.up].down = other.down;
            nodes[other.down].up = other.up;
            items[other.item].size--;
            y++;
        }
    }
}

inline void ExactCover::unhide(const int node)
{
    for (int y = node - 1; y != node; ) {
        const Node &other = nodes[y];
        if (other.item <= 0)
            y = other.down;
        else {
            nodes[other.up].down = y;
            nodes[other.down].up = y;
            items[other.item].size++;
            y--;
        }
    }
}

#endif
