#pragma once
#include<deque>
#include<optional>
#include<cstddef>

// Generic bounded undo history.
// Single Responsibility: tracks a fixed-depth stack of state snapshots.
//
// Implementation note: uses std::deque instead of std::stack so that dropping the oldest entry (front) is O(1) instead of the O(n) double-reversal that a stack-based trim would require.
//
// T = std::pair<size_t, Tag> in this project — (shotIndex, previousTag).
template<typename T>
class UndoStack{
public:
    explicit UndoStack(std::size_t maxDepth=50):m_maxDepth(maxDepth) {}
    //Push a snapshot. If the depth limit is reached, silently drops the oldest entry rather than refusing the push.
    void push(T state){
        if(m_deque.size() >= m_maxDepth) m_deque.pop_front();
        m_deque.push_back(std::move(state));
    }

    //Pop the most recent snapshot. Returns std::nullopt if empty.
    [[nodiscard]] std::optional<T> pop(){
        if(m_deque.empty()) return std::nullopt;
        T top = std::move(m_deque.back());
        m_deque.pop_back();
        return top;
    }

    [[nodiscard]] bool empty() const{return m_deque.empty();}
    [[nodiscard]] std::size_t size() const{return m_deque.size();}

    void clear() {m_deque.clear();}

private:
    std::deque<T> m_deque;
    std::size_t m_maxDepth;
};