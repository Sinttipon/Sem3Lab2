#pragma once
#include <cstddef>
#include "Exceptions.hpp"

// Двусвязный список. Голова это самый свежий элемент (MRU), хвост самый давний (LRU).
// Узлы выделяются по отдельности и не перемещаются, поэтому указатель на Node
// остаётся верным, пока этот узел не удалён.
template <typename T>
class LinkedList
{
public:
    struct Node
    {
        T data;
        Node *prev;
        Node *next;
        Node(const T &val) : data(val), prev(nullptr), next(nullptr) {}
    };

private:
    Node *head;
    Node *tail;
    std::size_t count;

public:
    LinkedList() : head(nullptr), tail(nullptr), count(0) {}

    ~LinkedList()
    {
        Clear();
    }

    // Список владеет узлами через сырые указатели: копирование дало бы двойное удаление.
    LinkedList(const LinkedList &) = delete;
    LinkedList &operator=(const LinkedList &) = delete;

    std::size_t GetLength() const
    {
        return count;
    }

    bool IsEmpty() const
    {
        return count == 0;
    }

    // Для обхода от самого свежего к самому давнему: for (n = GetHead(); n; n = n->next).
    const Node *GetHead() const
    {
        return head;
    }

    Node *PushFront(const T &value)
    {
        Node *newNode = new Node(value);
        if (IsEmpty())
        {
            head = tail = newNode;
        }
        else
        {
            newNode->next = head;
            head->prev = newNode;
            head = newNode;
        }
        count++;
        return newNode;
    }

    void PopBack()
    {
        if (IsEmpty())
            return;
        Node *temp = tail;
        if (head == tail)
        {
            head = tail = nullptr;
        }
        else
        {
            tail = tail->prev;
            tail->next = nullptr;
        }
        delete temp;
        count--;
    }

    void MoveToFront(Node *node)
    {
        if (!node || node == head)
            return;

        if (node == tail)
        {
            tail = tail->prev;
            tail->next = nullptr;
        }
        else
        {
            node->prev->next = node->next;
            node->next->prev = node->prev;
        }

        node->prev = nullptr;
        node->next = head;
        head->prev = node;
        head = node;
    }

    void RemoveNode(Node *node)
    {
        if (!node)
            return;
        if (node == head && node == tail)
        {
            head = tail = nullptr;
        }
        else if (node == head)
        {
            head = head->next;
            head->prev = nullptr;
        }
        else if (node == tail)
        {
            tail = tail->prev;
            tail->next = nullptr;
        }
        else
        {
            node->prev->next = node->next;
            node->next->prev = node->prev;
        }
        delete node;
        count--;
    }

    T GetTailData() const
    {
        if (IsEmpty())
            throw EmptyStructureException("LinkedList::GetTailData");
        return tail->data;
    }

    void Clear()
    {
        while (!IsEmpty())
        {
            PopBack();
        }
    }
};
