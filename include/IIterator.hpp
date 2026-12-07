#pragma once

template <typename TElement>
class IIterator
{
public:
    virtual ~IIterator() = default;

    virtual TElement GetCurrentItem() const = 0;

    virtual bool HasNext() const = 0;

    virtual bool Next() = 0;

    virtual bool TryGetCurrentItem(TElement &element) const = 0;
};
