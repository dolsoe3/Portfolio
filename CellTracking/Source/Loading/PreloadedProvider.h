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
// 읽는 곳은 만들 때만 쓰고 붙잡지 않는다. 칸마다 읽기 공급자(StreamingProvider)와 달리 그 뒤에는 필요 없다.
class PreloadedProvider final : public ICellDataProvider
{
public:
    // 가정: 추적기와 같은 격자를 받는다.
    // 어기면: 추적기가 요청한 칸이 이 공급자에게는 격자 밖일 수 있다.
    //         Debug에서는 assert로 멈추고, Release에서는 읽기에 실패한 칸처럼 빈 데이터를 결과로 넣는다.
    // 필요해지면: 추적기에 격자를 읽는 함수를 두고, 이 공급자는 그 격자로 만든다.
    PreloadedProvider(const ICellSource& source, const GridLayout& layout);

    void Request(CellCoord cell, RequestId request, std::shared_ptr<ResultQueue> results) override;

private:
    std::unordered_map<CellCoord, CellContent> _contents;
};

} // namespace CellTracking
