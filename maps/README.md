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
  - jixue/F1.yaml

links:
  - from: id/node
    to: id/node
    weight: 100 # 距离 / 时间
```
