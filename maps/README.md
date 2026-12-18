# 地图

## yaml scheme

单张地图

道路必填 `path`。有名称的道路可以加 `name`，无名小路可直接写成 `- path: [A01, 100, A02]`。

```yaml
id: outdoor
name: 室外
image: images/outdoor.jpg
scale: 0.1 # 每像素换算多少米

nodes:
  A01: [100, 100] # 像素坐标
  A02: [50, 50]

  jixue_east: [100, 200]

roads:
  - name: 道路1
    path: [A01, 100, jixue_east, 100, A02] # [node, time, node...] 需要以 node 结尾，时间单位为秒

places:
  汲学楼:
    A01: 正门
    jixue_east: 汲学楼东门
```

地图间连接

links.yaml

```yaml
maps:
  - map.yaml
  - indoor/c/passage.yaml

location:
  latitude: 39.929594  # 校园纬度
  longitude: 116.668783 # 校园经度

sunset_point:
  id: outdoor/SUNSET
  name: 足球场夕阳观景点
  position: [1490, 836]

walkable_areas:
  - name: 足球场可步行区
    bounds: [1265, 500, 1725, 1140] # 室外地图像素：左、上、右、下
    access_nodes: [outdoor/N17, outdoor/N24, outdoor/N13, outdoor/N23, outdoor/N22, outdoor/N25, outdoor/N18]

links:
  - from: outdoor/N69
    to: C-link/N69
    name: 进入 C 楼入口连廊
    distance: 0 # 米
    time: 0 # 秒
```

主窗口从 `links.yaml` 载入地图。第一项是室外地图。地图间的连接是双向的，通过完整的 `地图 ID/节点 ID` 明确指定。同一处入口在两张图里各有一个点时，可以用零距离、零用时连接。

勾选主窗口的“赏夕阳（今日）”后，室外终点的路线会显示当前出发时间、预计到达时间、当日日落时间和到达后需等候的时间。日落使用 `location` 的经纬度与系统本地日期计算；使用时设备时区应设置为校园当地时区。结果为天文估算，实际可见情况还受天气与建筑遮挡影响。

首次勾选“赏夕阳（今日）”且尚未选择终点时，会自动填入 `sunset_point`。`walkable_areas` 定义可直线通行的矩形区域；区域内任意两点及其周边 `access_nodes` 按直线步行，距离由地图比例换算，用时按 1.4 米/秒估算。区域在地图上以浅橙色显示，其内部连线不作为固定道路绘制。

`links.yaml` 的 `easter_egg` 定义月球彩蛋点。室外地图缩回全图时，或在全图上再点一次“−”，地图上沿会出现月牙。点击月牙会把月球设为终点。也可在终点框输入 `MOON`、`outdoor/MOON` 或“月球”，然后搜索或规划路线。

月球路线以公里和模拟步行年数显示。当前系统账号首次成功规划到月球时会弹出“校园之外”成就卡。以后可点月球路线结果旁的徽章重看。其他路线仍以米和秒显示。
