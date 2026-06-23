#define NOMINMAX
#include <windows.h> 
#include <iostream>
#include <vector>
#include <map>
#include <set>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <queue>
#include <fstream>

using namespace std;

struct Point {
    double x, y;

    Point(double x = 0, double y = 0) : x(x), y(y) {}

    bool operator<(const Point& other) const {
        if (fabs(x - other.x) > 1e-9) return x < other.x;
        return y < other.y - 1e-9;
    }

    bool operator==(const Point& other) const {
        return fabs(x - other.x) < 1e-9 && fabs(y - other.y) < 1e-9;
    }

};

struct Match {
    Point p1, p2, mid;
    double burnTime;  // время полного сгорания при поджоге с одного конца
    double length;

    Match(Point a, Point b, double t) : p1(a), p2(b), burnTime(t) {
        // средняя точка для горизонтальных/вертикальных спичек
        double midX = (p1.x + p2.x) / 2.0;
        double midY = (p1.y + p2.y) / 2.0;
        mid = Point(midX, midY);

    }
};

// граф: вершины - точки (концы и середины спичек)
// рёбра - части спичек от точки до точки
struct Edge {
    int to;
    double time;  // время прохождения по этому отрезку
};

// симуляция горения от заданной начальной точки
double simulateBurn(const vector<Match>& matches, const Point& startPoint) {
    // собираем все уникальные точки: концы спичек и их середины
    map<Point, int> pointToIndex;
    vector<Point> points;

    auto addPoint = [&](const Point& p) {
        if (pointToIndex.find(p) == pointToIndex.end()) {
            pointToIndex[p] = points.size();
            points.push_back(p);
        }
        };

    for (const auto& m : matches) {
        addPoint(m.p1);
        addPoint(m.p2);
        addPoint(m.mid);
    }

    int n = points.size();
    cout << "n = " << n << endl;
    vector<vector<Edge>> graph(n);

    // строим граф: для каждой спички разбиваем на два ребра (от конца до середины и от середины до конца)
    for (const auto& m : matches) {
        int idx1 = pointToIndex[m.p1];
        int idx2 = pointToIndex[m.p2];
        int idxMid = pointToIndex[m.mid];

        double halfTime = m.burnTime / 2.0;  // время горения половины спички

        // ребро от p1 до середины
        graph[idx1].push_back({ idxMid, halfTime });
        graph[idxMid].push_back({ idx1, halfTime });

        // ребро от p2 до середины
        graph[idx2].push_back({ idxMid, halfTime });
        graph[idxMid].push_back({ idx2, halfTime });
    }

    // Дейкстра для нахождения минимального времени поджога каждой точки
    vector<double> igniteTime(n, 1e100);
    int startIdx = pointToIndex[startPoint];
    igniteTime[startIdx] = 0.0;

    // приоритетная очередь: (время, вершина)
    priority_queue<pair<double, int>, vector<pair<double, int>>, greater<pair<double, int>>> pq;
    pq.push({ 0.0, startIdx });

    while (!pq.empty()) {
        auto [time, u] = pq.top();
        pq.pop();
        if (time > igniteTime[u] + 1e-9) continue;

        for (const auto& edge : graph[u]) {
            double newTime = time + edge.time;
            if (newTime < igniteTime[edge.to] - 1e-9) {
                igniteTime[edge.to] = newTime;
                pq.push({ newTime, edge.to });
            }
        }
    }

    // теперь для каждой спички вычисляем время её полного сгорания
    double maxBurnEnd = 0.0;

    for (const auto& m : matches) {
        int idx1 = pointToIndex[m.p1];
        int idx2 = pointToIndex[m.p2];
        int idxMid = pointToIndex[m.mid];

        double t1 = igniteTime[idx1];
        double t2 = igniteTime[idx2];
        double t3 = igniteTime[idxMid];

        // Создаем события (время, количество направлений)
        vector<pair<double, int>> events;
        events.push_back({ t1, 1 });  // конец дает 1 направление
        events.push_back({ t2, 1 });  // конец дает 1 направление
        events.push_back({ t3, 2 });  // середина дает 2 направления

        sort(events.begin(), events.end());

        // Объединяем одновременные события
        vector<pair<double, int>> merged;
        for (size_t i = 0; i < events.size(); i++) {
            if (i == 0 || fabs(events[i].first - events[i - 1].first) > 1e-9) {
                merged.push_back(events[i]);
            }
            else {
                merged.back().second += events[i].second;
            }
        }

        double remaining = m.burnTime;
        double currentTime = merged[0].first;
        int currentSpeed = merged[0].second;

        for (size_t i = 1; i < merged.size() && remaining > 1e-9; i++) {
            double dt = merged[i].first - currentTime;
            double maxBurn = currentSpeed * dt;

            if (maxBurn >= remaining - 1e-9) {
                currentTime += remaining / currentSpeed;
                remaining = 0;
            }
            else {
                remaining -= maxBurn;
                currentTime = merged[i].first;
                currentSpeed += merged[i].second;
            }
        }

        if (remaining > 1e-9) {
            currentTime += remaining / currentSpeed;
        }

        double finishTime = currentTime;
        cout << "finishTime = " << finishTime << endl;
        maxBurnEnd = max(maxBurnEnd, finishTime);
    }

    // проверяем, все ли спички сгорели к моменту maxBurnEnd
    // если нет, увеличиваем время
    bool allBurned = false;
    double finalTime = maxBurnEnd;

    while (!allBurned) {
        allBurned = true;
        for (const auto& m : matches) {
            int idx1 = pointToIndex[m.p1];
            int idx2 = pointToIndex[m.p2];
            int idx3 = pointToIndex[m.mid];

            double t1 = igniteTime[idx1];
            double t2 = igniteTime[idx2];
            double t3 = igniteTime[idx3];

            double burned = 0.0;

            // горение от первого конца
            if (t1 <= finalTime) {
                double timeFrom1 = finalTime - t1;
                burned += min(timeFrom1, m.burnTime);
            }

            // горение от второго конца
            if (t2 <= finalTime) {
                double timeFrom2 = finalTime - t2;
                burned += min(timeFrom2, m.burnTime);
            }

            // горение от середины - ИСПРАВЛЕНО
            if (t3 <= finalTime && t3 < min(t1, t2) + m.burnTime / 2) {
                // Середина загорелась НЕ от огня с этой спички (раньше, чем могла бы)
                // Значит, это внешний поджог - добавляем 2 направления
                double timeFrom3 = finalTime - t3;
                // Но нужно учитывать, что участки от концов могли уже сгореть
                double burnedFromMid = min(timeFrom3, m.burnTime) * 2; // упрощенно
                burned += burnedFromMid;
            }

            if (burned + 1e-9 < m.burnTime) {
                allBurned = false;
                double needMore = m.burnTime - burned;

                int effectiveSpeed = 0;
                if (t1 <= finalTime) effectiveSpeed += 1;
                if (t2 <= finalTime) effectiveSpeed += 1;
                if (t3 <= finalTime) effectiveSpeed += 2;

                if (effectiveSpeed > 0) {
                    finalTime += needMore / effectiveSpeed;
                }
                else {
                    finalTime += needMore;
                }
                break;
            }
        }
    }
    cout << "finalTime = " << finalTime << endl;
    return finalTime;
}

int main() {
    ifstream inputFile("f.in.txt");
    ofstream outputFile("f.out.txt");

    if (!inputFile.is_open()) {
        cerr << "f.in" << endl;
        return 1;
    }

    int n;
    inputFile >> n;

    vector<Match> matches;
    set<Point> allPoints;

    for (int i = 0; i < n; i++) {
        int x1, y1, x2, y2, t;
        inputFile >> x1 >> y1 >> x2 >> y2 >> t;
        Point p1(x1, y1);
        Point p2(x2, y2);
        matches.emplace_back(p1, p2, t);
        allPoints.insert(p1);
        allPoints.insert(p2);
    }

    inputFile.close();

    double minX = 1000, maxX = -1000, minY = 1000, maxY = -1000;
    for (const auto& p : allPoints) {
        minX = min(minX, p.x);
        maxX = max(maxX, p.x);
        minY = min(minY, p.y);
        maxY = max(maxY, p.y);
    }

    minX -= 2;
    maxX += 2;
    minY -= 2;
    maxY += 2;

    Point bestPoint;
    double bestTime = 1e100;

    for (int x = minX; x <= maxX; x++) {
        for (int y = minY; y <= maxY; y++) {
            Point candidate(x, y);

            bool valid = false;
            for (const auto& m : matches) {
                if (candidate == m.p1 || candidate == m.p2 || candidate == m.mid) {
                    valid = true;
                    break;
                }
                if ((m.p1.x == m.p2.x && m.p1.x == x && min(m.p1.y, m.p2.y) <= y && y <= max(m.p1.y, m.p2.y)) ||
                    (m.p1.y == m.p2.y && m.p1.y == y && min(m.p1.x, m.p2.x) <= x && x <= max(m.p1.x, m.p2.x))) {
                    valid = true;
                    break;
                }
                if (abs(m.p1.x - m.p2.x) == 1 && abs(m.p1.y - m.p2.y) == 1) {
                    if ((x == m.p1.x || x == m.p2.x) && (y == m.p1.y || y == m.p2.y)) {
                        valid = true;
                        break;
                    }
                    if ((x == m.mid.x && y == m.mid.y)) {
                        valid = true;
                        break;
                    }
                }
            }

            if (!valid) continue;

            double time = simulateBurn(matches, candidate);
            if (time < bestTime - 1e-9) {
                bestTime = time;
                bestPoint = candidate;
            }
        }
    }

    outputFile << bestPoint.x << " " << bestPoint.y << endl;
    outputFile << fixed << setprecision(2) << bestTime << endl;

    outputFile.close();

    return 0;
}
