#ifndef FRAUDRANK_H
#define FRAUDRANK_H

#include "CSRGraph.h"
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <iomanip>
#include <fstream>
#include <random>

using namespace std;

class FraudRank {
private:
    CSRGraph& graph;
    double alpha;           // teleportation probability
    double epsilon;         // convergence threshold
    
    vector<double> rankScores;
    unordered_set<int> seedIndices;
    bool hasComputed;
    
public:
    FraudRank(CSRGraph& g, double a = 0.15, double eps = 1e-6)
        : graph(g), alpha(a), epsilon(eps), hasComputed(false) {
        rankScores.resize(g.numNodes, 0.0);
    }
    
    void setSeedNodes(const vector<int>& seedOriginalIds) {
        seedIndices.clear();
        for (int originalId : seedOriginalIds)
            if (graph.getIndex(originalId) != -1)
                seedIndices.insert(graph.getIndex(originalId));
    }
    
    // Power Iteration Method
    void compute() {
        auto start = chrono::high_resolution_clock::now();
        
        // Initialize personalization vector
        vector<double> personalization(graph.numNodes, 0.0);
        double seedProb = 1.0 / seedIndices.size();
        
        for (int idx : seedIndices) {
            personalization[idx] = seedProb;
            rankScores[idx] = seedProb;
        }
        
        // Power iteration (no limit, iterate until convergence)
        int iteration = 0;
        double delta = 1.0;
        
        while (delta > epsilon) {
            vector<double> newRanks(graph.numNodes, 0.0);
            
            // Teleportation
            for (int i = 0; i < graph.numNodes; i++) {
                newRanks[i] = alpha * personalization[i];
            }
            
            // Handle dangling nodes
            double danglingSum = 0.0;
            for (int i = 0; i < graph.numNodes; i++) {
                if (graph.isDangling(i)) {
                    danglingSum += rankScores[i];
                }
            }
            
            double danglingContribution = (1.0 - alpha) * danglingSum / seedIndices.size();
            for (int idx : seedIndices) {
                newRanks[idx] += danglingContribution;
            }
            
            // Propagation via CSR
            for (int i = 0; i < graph.numNodes; i++) {
                if (!graph.isDangling(i)) {
                    double outDegree = graph.getOutdegree(i);
                    double contribution = (1.0 - alpha) * rankScores[i] / outDegree;
                    
                    int start = graph.rowPtr[i];
                    int end = graph.rowPtr[i + 1];
                    for (int j = start; j < end; j++) {
                        int neighbor = graph.colIdx[j];
                        newRanks[neighbor] += contribution;
                    }
                }
            }
            
            // Compute delta (L1 norm)
            delta = 0.0;
            for (int i = 0; i < graph.numNodes; i++) {
                delta += abs(newRanks[i] - rankScores[i]);
            }
            
            rankScores = newRanks;
            iteration++;
        }
        
        auto end = chrono::high_resolution_clock::now();
        auto duration = chrono::duration_cast<chrono::milliseconds>(end - start);
        
        cout << "\nConverged in " << iteration << " iterations" << endl;
        cout << "Final delta: " << delta << endl;
        cout << "Time taken: " << duration.count() << " ms" << endl;
        
        hasComputed = true;
        normalizeScores();
    }
    
    // Monte Carlo Approximation (Random Walk)
    void computeMonteCarlo(int numWalks = 10000, int walkLength = 100) {
        
        // Initialize visit counts
        vector<int> visitCounts(graph.numNodes, 0);
        fill(rankScores.begin(), rankScores.end(), 0.0);
        
        // Random number generator
        random_device rd;
        mt19937 gen(rd());
        uniform_real_distribution<> prob(0.0, 1.0);
        
        // Convert seed set to vector
        vector<int> seedVector(seedIndices.begin(), seedIndices.end());
        uniform_int_distribution<> seedDist(0, seedVector.size() - 1);
        
        int totalSteps = 0;
        auto start = chrono::high_resolution_clock::now();

        // Perform random walks
        for (int walk = 0; walk < numWalks; walk++) {
            int current = seedVector[seedDist(gen)];
            
            for (int step = 0; step < walkLength; step++) {
                visitCounts[current]++;
                totalSteps++;
                
                // Teleport with probability alpha
                if (prob(gen) < alpha) {
                    current = seedVector[seedDist(gen)];
                    continue;
                }
                
                // Follow random outlink
                int outdegree = graph.getOutdegree(current);
                if (outdegree == 0) {
                    current = seedVector[seedDist(gen)];
                    continue;
                }
                
                int start = graph.rowPtr[current];
                int end = graph.rowPtr[current + 1];
                uniform_int_distribution<> neighborDist(0, outdegree - 1);
                int offset = neighborDist(gen);
                current = graph.colIdx[start + offset];
            }
        }
        
        // Convert visit counts to probabilities
        for (int i = 0; i < graph.numNodes; i++) {
            rankScores[i] = (double)visitCounts[i] / totalSteps;
        }
        
        auto end = chrono::high_resolution_clock::now();
        auto duration = chrono::duration_cast<chrono::milliseconds>(end - start);
        
        cout << "Total steps: " << totalSteps << endl;
        cout << "Time taken: " << duration.count() << " ms" << endl;
        
        hasComputed = true;
        normalizeScores();
    }
    
    void normalizeScores() {
        // Find minimum seed score
        double minSeedScore = 1e9;
        for (int idx : seedIndices) {
            minSeedScore = min(minSeedScore, rankScores[idx]);
        }
        
        // Normalize so all seeds have score 1.0
        if (minSeedScore > 0) {
            for (int i = 0; i < graph.numNodes; i++) {
                rankScores[i] /= minSeedScore;
                if (rankScores[i] > 1.0) rankScores[i] = 1.0;
            }
        }
        
        // Verify
        int seedsAtOne = 0;
        for (int idx : seedIndices) {
            if (abs(rankScores[idx] - 1.0) < 1e-9) seedsAtOne++;
        }
    }
    
    double getScore(int originalId) const {
        int idx = graph.getIndex(originalId);
        if (idx != -1 && idx < rankScores.size()) {
            return rankScores[idx];
        }
        return 0.0;
    }
    
    vector<pair<int, double>> getTopK(int k) const {
        vector<pair<int, double>> scores;
        for (int i = 0; i < graph.numNodes; i++) {
            scores.push_back({graph.getOriginalId(i), rankScores[i]});
        }
        
        sort(scores.begin(), scores.end(),
             [](const auto& a, const auto& b) { return a.second > b.second; });
        
        if (k > scores.size()) k = scores.size();
        return vector<pair<int, double>>(scores.begin(), scores.begin() + k);
    }
    
    void displayTopK(int k = 50) const {
        cout << "\n=== Top " << k << " Suspicious Nodes ===" << endl;
        
        auto topK = getTopK(k);
        for (int i = 0; i < topK.size(); i++) {
            int originalId = topK[i].first;
            int idx = graph.getIndex(originalId);
            cout << setw(3) << (i+1) << ". Node " << setw(6) << originalId 
                 << " - Score: " << fixed << setprecision(6) << topK[i].second
                 << " (out: " << graph.getOutdegree(idx) 
                 << ", in: " << graph.getIndegree(idx) << ")" << endl;
        }
    }
    
    void saveResults(const string& filename, int topK = 5000) const {
        ofstream out(filename);
        auto top = getTopK(topK);
        
        out << "Rank,NodeID,Score,Outdegree,Indegree" << endl;
        for (int i = 0; i < top.size(); i++) {
            int originalId = top[i].first;
            int idx = graph.getIndex(originalId);
            out << (i+1) << "," << originalId << "," 
                << fixed << setprecision(6) << top[i].second << ","
                << graph.getOutdegree(idx) << ","
                << graph.getIndegree(idx) << endl;
        }
        out.close();
    }

    static double computeTopKOverlap(const vector<pair<int, double>>& ranks1,
                                     const vector<pair<int, double>>& ranks2,
                                     int k) {
        if (k > ranks1.size() || k > ranks2.size()) {
            k = min(ranks1.size(), ranks2.size());
        }
        
        unordered_set<int> top1, top2;
        for (int i = 0; i < k; i++) {
            top1.insert(ranks1[i].first);
            top2.insert(ranks2[i].first);
        }
        
        int overlap = 0;
        for (int node : top1) {
            if (top2.find(node) != top2.end()) {
                overlap++;
            }
        }
        
        return (100.0 * overlap / k);
    }
};
#endif // FRAUDRANK_H