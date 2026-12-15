# parameter — 参数化建模会话参数

由 `.rmdef` 生成，请修改声明后重新生成。

参数对可混排且顺序可调；位置参数必须保持相对顺序。`--` 之后均为位置值。
运行时输入 `help parameter` 可查询本模块，是否绑定业务以运行时帮助为准。

## parameter.set

设置当前会话中的数值参数

```text
parameter.set <name> --value <number>
parameter.set --help
```

首次设置时创建参数，再次设置同名参数时更新其值。

| 参数 | 绑定 | 类型 | 约束 | 必填 / 默认 | 单位 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| name | 位置 1 | string |  | 必填 |  | 非空参数名 |
| value | --value | float |  | 必填 |  | 有限数值 |

返回：float — 设置后的参数值。

失败时返回错误码、参数路径、期望值及实际输入，不执行业务。业务前提由处理函数检查；失败不代表前序命令回滚。

```
parameter.set width --value 120.5
```

```
rm.execute("parameter.set", "width", value=120.5)
```

## parameter.list

查询当前会话中的所有参数

```text
parameter.list
parameter.list --help
```



| 参数 | 绑定 | 类型 | 约束 | 必填 / 默认 | 单位 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |

返回：object — 参数名到数值的映射。

失败时返回错误码、参数路径、期望值及实际输入，不执行业务。业务前提由处理函数检查；失败不代表前序命令回滚。

```
parameter.list
```

```
parameters = rm.execute("parameter.list")
```

