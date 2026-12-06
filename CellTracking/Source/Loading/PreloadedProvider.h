#pragma once

#include "Core/GridLayout.h"
#include "Loading/CellContent.h"
#include "Loading/ICellDataProvider.h"
#include "Loading/ICellSource.h"

#include <unordered_map>

namespace CellTracking
{

// 만들 때 격자의 모든 칸을 읽어 두고, 요청이 오면 메모리에서 바로 결과를 넣는다.
// 메모리를 더 쓰는 대신 기다림이 없다. 데이터가 작거나 규칙이 자주 바뀌는 시기에 알맞다.
class PreloadedProvider final : public ICellDataProvider
{
public:
    PreloadedProvider(const ICellSource& source, const GridLayout& layout);

    void Request(CellCoord cell, RequestId request, std::shared_ptr<ResultQueue> results) override;

private:
    std::unordered_map<CellCoord, CellContent> _contents;
};

} // namespace CellTracking
