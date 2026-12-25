-- 种子题库：覆盖全部 6 种题型，便于 P1 直接跑通练习闭环
INSERT OR IGNORE INTO question_banks (id, name, description) VALUES
(1, '默认题库', 'QuizEase 示例题库，覆盖六种题型');

INSERT OR IGNORE INTO questions
    (id, bank_id, type, stem, options, correct_options, blank_answers, reference_answer, analysis, score, difficulty, tags, source_ref)
VALUES
(1, 1, 'single',
 '下列哪一项是 Qt6 中用于单选的控件？',
 '["QRadioButton","QCheckBox","QLineEdit","QTextEdit"]',
 '[0]', '[]', '',
 'QRadioButton 提供互斥选择，常配合 QButtonGroup 使用。',
 1.0, 1, '["Qt6","控件"]', 'seed'),

(2, 1, 'multiple',
 '以下哪些控件可用于文本输入？',
 '["QLineEdit","QTextEdit","QRadioButton","QCheckBox"]',
 '[0,1]', '[]', '',
 'QLineEdit 单行输入，QTextEdit 多行输入；后两者只做选择。',
 2.0, 2, '["Qt6","控件"]', 'seed'),

(3, 1, 'judge',
 'QCheckBox 适合表达互斥的单选语义。',
 '["正确","错误"]',
 '[1]', '[]', '',
 '互斥单选应使用 QRadioButton；QCheckBox 用于可多选场景。',
 1.0, 1, '["Qt6"]', 'seed'),

(4, 1, 'fillblank',
 'Qt6 中多行富文本编辑控件是 ____，单行输入控件是 ____。',
 '[]', '[]',
 '["QTextEdit","QLineEdit"]', '',
 '两空依次填 QTextEdit 与 QLineEdit。',
 2.0, 2, '["Qt6","控件"]', 'seed'),

(5, 1, 'shortanswer',
 '简述插件化架构中「宿主不编译期链接具体插件」的意义。',
 '[]', '[]', '[]',
 '参考要点：宿主只依赖 api 契约；插件以独立构建目标产出，可按元数据在运行期加载/替换；新增功能=新增插件，降低耦合、便于独立编译与升级。',
 '本题为主观题，仅记录是否做过，不计入总成绩。',
 0.0, 3, '["架构"]', 'seed'),

(6, 1, 'proof',
 '证明：对任意整数 n，若 n 为偶数，则 n^2 为偶数。',
 '[]', '[]', '[]',
 '参考要点：设 n = 2k（k 为整数），则 n^2 = 4k^2 = 2(2k^2)，因 2k^2 为整数，故 n^2 为偶数。',
 '本题为主观题，仅记录是否做过，不计入总成绩。',
 0.0, 3, '["证明"]', 'seed');
