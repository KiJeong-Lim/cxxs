#include "scratch.hpp"

namespace
{
    bool readMenuNumber(const String &line, int &menu) // exactly one whole number on the line
    {
        try {
            const Array<int> nums = IntegerHelper::scanIntegers(line);
            if (nums.size() != 1)
                return false;
            menu = nums[0];
            return true;
        }
        catch (const std::invalid_argument &) {
            return false;
        }
    }
}

int main(void)
{
    scratch::main();
    return 0;
}

void scratch::main()
{
    int menu = 0;
    std::string prompt = "";

    std::cout << "<><> Project: scratch <><><><><><><>\n";
    std::cout << std::endl;
    std::cout << "[Menu]\n";
    std::cout << "\n";
    std::cout << "#1 Solve nonogram\n";
    std::cout << "#2 Solve 15-puzzle\n";
    std::cout << "#3 Solve nonogram (fast mode)\n";
    std::cout << "#4 Try the console line editor\n";
    std::cout << "#5 Solve sudoku\n";
    std::cout << "#6 Try the LCD printer\n";
    std::cout << "#7 Solve pentomino\n";
    std::cout << "\n";
    std::cout << "Enter the number of the menu: ";
    std::cout.flush();
    std::getline(std::cin, prompt);
    if (readMenuNumber(prompt, menu)) {
        switch (menu) {
        case 1:
            scratch::solvenonogram();
            break;
        case 2:
            scratch::fifteenpuzzle();
            break;
        case 3:
            scratch::solvenonogram(Nonogram::Solver::Mode::fast);
            break;
        case 4:
            test::io();
            break;
        case 5:
            scratch::sudoku();
            break;
        case 6:
            test::lcd();
            break;
        case 7:
            scratch::pentomino();
            break;
        default:
            std::cout << "No menu selected...\n";
            break;
        }
        std::cout << std::endl;
    }
    else
        std::cout << "Bad input...\n";
    press_any_key();
}
