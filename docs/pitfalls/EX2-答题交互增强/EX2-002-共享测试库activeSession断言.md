# EX2-002 共享测试数据库不能假定 activeSession 为 0

- 模块：`tests/tst_database.cpp`
- 分层：`test`
- 严重度：`minor`

## 问题

新增 `abandonSession` 回归用例时，终止一个未完成会话后断言 `activeSession(bank) == 0` 失败（实际返回先前用例遗留的未完成会话 id）。CTest 报 `tst_database Failed`，但 QtTest 默认输出被吞，临时用 `-o result.xml,xml` 才定位到断言行。

## 原因

`tst_database` 的 `m_dir` 为类成员，各测试共用同一个 SQLite 文件；`sessionResumeAndSelfAssessment` 会留下一个未完成会话，因此当前题库下可能还存在其他未完成会话，`activeSession` 不保证为 0。

## 解决方案

将断言改为 `activeSession(bank) != abandoned`，并继续校验被终止会话的组卷与草稿已级联删除、统计会话数与错题数不变。

## 预防措施

- 共享测试库中的断言应针对「本次操作的 id/增量」，避免依赖全局计数为 0。
- QtTest 失败无输出时可用 `tst_xxx.exe -o result.xml,xml` 导出 XML 定位具体断言。
