#ifndef CSRGRAPH_H
#define CSRGRAPH_H

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

using namespace std;

class CSRGraph
{
public:
    int numNodes;
    vector<int> nodeIds;                   // Original node IDs
    unordered_map<int, int> nodeIdToIndex; // Map original ID to index [0, N-1]

    // CSR format for outlinks
    vector<int> rowPtr; // rowPtr[i] = start of node i's outlinks in colIdx
    vector<int> colIdx; // Column indices (target nodes)

    // CSR format for inlinks (transpose)
    vector<int> rowPtrT; // Transpose row pointers
    vector<int> colIdxT; // Transpose column indices

    CSRGraph() : numNodes(0) {}

    // Build CSR from edge list file
    void loadFromFile(const string &filename)
    {
        cout << "Loading graph from " << filename << "..." << endl;

        // Temporary storage using adjacency lists
        unordered_map<int, vector<int>> outlinks;
        unordered_map<int, vector<int>> inlinks;
        unordered_set<int> nodeSet;

        ifstream file(filename);
        if (!file.is_open())
        {
            cerr << "Error opening file: " << filename << endl;
            return;
        }

        string line;
        int edgeCount = 0;

        while (getline(file, line))
        {
            // Skip comments and empty lines
            if (line[0] == '#' || line.empty())
                continue;

            istringstream iss(line);
            int from, to;
            if (iss >> from >> to)
            {
                nodeSet.insert(from);
                nodeSet.insert(to);
                outlinks[from].push_back(to);
                inlinks[to].push_back(from);
                edgeCount++;
            }
        }
        file.close();

        cout << "Loaded " << edgeCount << " edges" << endl;

        // Build CSR format
        buildFromAdjacencyList(outlinks, inlinks, nodeSet);
    }

    void buildFromAdjacencyList(const unordered_map<int, vector<int>> &outlinks,
                                const unordered_map<int, vector<int>> &inlinks,
                                const unordered_set<int> &nodeSet)
    {
        numNodes = nodeSet.size();
        nodeIds.assign(nodeSet.begin(), nodeSet.end());
        sort(nodeIds.begin(), nodeIds.end());

        // Build mapping from original ID to index
        for (int i = 0; i < numNodes; i++)
            nodeIdToIndex[nodeIds[i]] = i;

        // Build CSR for outlinks
        rowPtr.resize(numNodes + 1);
        rowPtr[0] = 0;

        for (int i = 0; i < numNodes; i++)
        {
            int nodeId = nodeIds[i];
            auto it = outlinks.find(nodeId);
            int degree = (it != outlinks.end()) ? it->second.size() : 0;
            rowPtr[i + 1] = rowPtr[i] + degree;
        }

        colIdx.resize(rowPtr[numNodes]);
        int pos = 0;
        for (int i = 0; i < numNodes; i++)
        {
            int nodeId = nodeIds[i];
            auto it = outlinks.find(nodeId);
            if (it != outlinks.end())
                for (int neighbor : it->second)
                    colIdx[pos++] = nodeIdToIndex[neighbor];
        }

        // Build CSR for inlinks (transpose)
        rowPtrT.resize(numNodes + 1);
        rowPtrT[0] = 0;

        for (int i = 0; i < numNodes; i++)
        {
            int nodeId = nodeIds[i];
            auto it = inlinks.find(nodeId);
            int degree = (it != inlinks.end()) ? it->second.size() : 0;
            rowPtrT[i + 1] = rowPtrT[i] + degree;
        }

        colIdxT.resize(rowPtrT[numNodes]);
        pos = 0;
        for (int i = 0; i < numNodes; i++)
        {
            int nodeId = nodeIds[i];
            auto it = inlinks.find(nodeId);
            if (it != inlinks.end())
                for (int neighbor : it->second)
                    colIdxT[pos++] = nodeIdToIndex[neighbor];
        }

        cout << "CSR graph built: " << numNodes << " nodes, " << colIdx.size() << " edges" << endl;
    }

    int getOutdegree(int idx) const
    {
        return rowPtr[idx + 1] - rowPtr[idx];
    }

    int getIndegree(int idx) const
    {
        return rowPtrT[idx + 1] - rowPtrT[idx];
    }

    vector<int> getOutlinks(int idx) const
    {
        int start = rowPtr[idx];
        int end = rowPtr[idx + 1];
        return vector<int>(colIdx.begin() + start, colIdx.begin() + end);
    }

    vector<int> getInlinks(int idx) const
    {
        int start = rowPtrT[idx], end = rowPtrT[idx + 1];
        return vector<int>(colIdxT.begin() + start, colIdxT.begin() + end);
    }

    bool isDangling(int idx) const
    {
        return getOutdegree(idx) == 0;
    }

    int getOriginalId(int idx) const
    {
        return nodeIds[idx];
    }

    int getIndex(int originalId) const
    {
        auto it = nodeIdToIndex.find(originalId);
        if (it != nodeIdToIndex.end())
            return it->second;
        return -1; // Not found
    }
};

#endif