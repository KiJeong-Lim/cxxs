#ifndef EXACTCOVER_HPP
#define EXACTCOVER_HPP

#include "scratch.hpp"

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
// is as cheap as making it, and nothing is ever copied.
class ExactCover {
public:
    explicit ExactCover(int primary, int secondary = 0);
    int addOption(const Array<int> &option); // returns the option's number, counting from 0
    int optionCount(void) const;
    // Calls visit(options) for each solution, with the numbers of its options, until it
    // returns false or there are no more.
    template <typename VISIT>
    void solve(VISIT visit)
    {
        choice_count = 0;
        chosen.clear();
        search(visit);
    }
    std::size_t choices(void) const; // the options that the last solve() tried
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
    Array<int> chosen; // the options of the partial solution
    std::size_t choice_count;
    template <typename VISIT>
    bool search(VISIT &visit); // false once a visit has returned false
    int fewestOptions(void) const;
    int optionOf(int node) const;
    void cover(int item);
    void uncover(int item);
    void hide(int node);
    void unhide(int node);
};

inline ExactCover::ExactCover(const int primary, const int secondary)
    : items{ }, nodes{ }, chosen{ }, choice_count{ 0 }
{
    if (primary < 0 || secondary < 0)
        throw std::invalid_argument{ "ExactCover: a negative number of items" };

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
    const int first = static_cast<int>(nodes.size());

    for (std::size_t k = 0; k < option.size(); k++) {
        if (option[k] < 0 || option[k] + 1 >= static_cast<int>(items.size()))
            throw std::invalid_argument{ "ExactCover: an option with an item that does not exist" };
        for (std::size_t l = 0; l < k; l++)
            if (option[l] == option[k])
                throw std::invalid_argument{ "ExactCover: an option with the same item twice" };
    }
    if (option.empty())
        throw std::invalid_argument{ "ExactCover: an option without items" };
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

template <typename VISIT>
bool ExactCover::search(VISIT &visit)
{
    bool going = true;

    if (items[0].right == 0) // every primary item is covered
        return visit(static_cast<const Array<int> &>(chosen));

    const int item = fewestOptions();

    cover(item);
    for (int x = nodes[item].down; x != item && going; x = nodes[x].down) {
        choice_count++;
        chosen.push_back(optionOf(x));
        for (int y = x + 1; y != x; ) { // the option's other items, round from x to x
            if (nodes[y].item <= 0)
                y = nodes[y].up;
            else
                cover(nodes[y++].item);
        }
        going = search(visit);
        for (int y = x - 1; y != x; ) { // the same items in the opposite order
            if (nodes[y].item <= 0)
                y = nodes[y].down;
            else
                uncover(nodes[y--].item);
        }
        chosen.pop_back();
    }
    uncover(item);
    return going;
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
