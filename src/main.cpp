#include "CSRGraph.h"
#include "FraudRank.h"
#include <iostream>
#include <random>

using namespace std;

// Seed selection strategies
vector<int> selectSeedsByIndegree(const CSRGraph &graph, int seedCount)
{
    vector<pair<int, int>> indegrees;

    for (int i = 0; i < graph.numNodes; i++)
    {
        int originalId = graph.getOriginalId(i);
        indegrees.push_back({originalId, graph.getIndegree(i)});
    }

    sort(indegrees.begin(), indegrees.end(), [](const auto &a, const auto &b)
         { return a.second > b.second; });

    vector<int> seeds;
    for (int i = 0; i < min(seedCount, (int)indegrees.size()); i++)
        seeds.push_back(indegrees[i].first);

    return seeds;
}

vector<int> selectSeedsByOutdegree(const CSRGraph &graph, int seedCount)
{
    vector<pair<int, int>> outdegrees;

    for (int i = 0; i < graph.numNodes; i++)
    {
        int originalId = graph.getOriginalId(i);
        outdegrees.push_back({originalId, graph.getOutdegree(i)});
    }

    sort(outdegrees.begin(), outdegrees.end(),
         [](const auto &a, const auto &b)
         { return a.second > b.second; });

    vector<int> seeds;
    for (int i = 0; i < min(seedCount, (int)outdegrees.size()); i++)
        seeds.push_back(outdegrees[i].first);

    return seeds;
}

vector<int> selectSeedsRandomly(const CSRGraph &graph, int seedCount)
{
    vector<int> allNodes;
    for (int i = 0; i < graph.numNodes; i++)
        allNodes.push_back(graph.getOriginalId(i));

    random_device rd;
    mt19937 gen(rd());
    shuffle(allNodes.begin(), allNodes.end(), gen);

    vector<int> seeds;
    for (int i = 0; i < min(seedCount, (int)allNodes.size()); i++)
        seeds.push_back(allNodes[i]);

    return seeds;
}

int main(int argc, char *argv[])
{
    string filename = "Wiki-Vote.txt";
    int seedCount = 50;
    double alpha = 0.15;
    string mode = "power"; // power, monte

    // Parse command line arguments
    if (argc > 1)
        filename = argv[1];
    if (argc > 2)
        seedCount = stoi(argv[2]);
    if (argc > 3)
        alpha = stod(argv[3]);
    if (argc > 4)
        mode = argv[4];

    cout << "=== Fraud Detection System (BadRank) ===" << endl;
    cout << "Dataset: " << filename << endl;
    cout << "Seeds: " << seedCount << endl;
    cout << "Alpha: " << alpha << endl;
    cout << "Mode: " << mode << endl
         << endl;

    // Load graph in CSR format
    CSRGraph graph;
    graph.loadFromFile(filename);

    // Select seed nodes (simulating known fraudsters)
    cout << "\n=== Seed Selection ===" << endl;
    cout << "Strategy: Random selection (simulating known fraudsters)" << endl;
    vector<int> seeds = selectSeedsRandomly(graph, seedCount);

    cout << "\nSample seeds (first 10):" << endl;
    // for (int i = 0; i < min(10, (int)seeds.size()); i++)
    // {
    //     int idx = graph.getIndex(seeds[i]);
    //     cout << "  Node " << seeds[i]
    //          << " (out: " << graph.getOutdegree(idx)
    //          << ", in: " << graph.getIndegree(idx) << ")" << endl;
    // }

    // Run selected mode

    // Power Iteration (no iteration limit)
    cout << "\n"
         << string(60, '=') << endl;
    cout << "Running Power Iteration (until convergence)" << endl;
    cout << string(60, '=') << endl;

    FraudRank fr(graph, alpha);
    fr.setSeedNodes(seeds);
    fr.compute();
    fr.saveResults("badrank_power.csv", 5000);

    vector<pair<int, double>> topPower = fr.getTopK(100);

    // Monte Carlo
    cout << "\n"
         << string(60, '=') << endl;
    cout << "Running Monte Carlo Random Walk" << endl;
    cout << string(60, '=') << endl;

    fr.computeMonteCarlo(10000, 100);
    fr.saveResults("badrank_monte.csv", 5000);

    cout << FraudRank::computeTopKOverlap(topPower, fr.getTopK(100), 100);
    return 0;
}