-- ============================================================================
--  schema.sql —— QuizEase 数据库结构（SQLite 3）
--  说明：
--    1. 全部语句使用 IF NOT EXISTS，可重复执行。
--    2. 题型六值：single / multiple / judge / fillblank / shortanswer / proof。
--       前四种为客观题（自动判分计入成绩），后两种为主观题（只标记是否做过）。
--    3. options / correct_options / tags / answer_json 均以 JSON 文本存放。
--    4. blank_answers 为 JSON 数组，每个元素对应一空，可接受写法用 "|" 分隔。
--    5. 所有时间字段统一 ISO-8601 文本（yyyy-MM-dd HH:mm:ss）。
-- ============================================================================

PRAGMA foreign_keys = ON;

-- ------------------------------ 题库（分类） ------------------------------
CREATE TABLE IF NOT EXISTS question_banks (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    name        TEXT    NOT NULL UNIQUE,
    description TEXT    NOT NULL DEFAULT '',
    created_at  TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- ------------------------------ 题目 ------------------------------
CREATE TABLE IF NOT EXISTS questions (
    id               INTEGER PRIMARY KEY AUTOINCREMENT,
    bank_id          INTEGER NOT NULL DEFAULT 1 REFERENCES question_banks(id) ON DELETE CASCADE,
    type             TEXT    NOT NULL CHECK (type IN
                        ('single','multiple','judge','fillblank','shortanswer','proof')),
    stem             TEXT    NOT NULL,
    options          TEXT    NOT NULL DEFAULT '[]',
    correct_options  TEXT    NOT NULL DEFAULT '[]',
    blank_answers    TEXT    NOT NULL DEFAULT '[]',
    reference_answer TEXT    NOT NULL DEFAULT '',
    analysis         TEXT    NOT NULL DEFAULT '',
    score            REAL    NOT NULL DEFAULT 1.0,
    difficulty       INTEGER NOT NULL DEFAULT 0,
    tags             TEXT    NOT NULL DEFAULT '[]',
    source_ref       TEXT    NOT NULL DEFAULT '',
    created_at       TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

CREATE INDEX IF NOT EXISTS idx_questions_bank ON questions(bank_id);
CREATE INDEX IF NOT EXISTS idx_questions_type ON questions(type);

-- --------------------------- 练习会话 ---------------------------
-- 成绩只统计客观题；主观题只统计「是否做过」
CREATE TABLE IF NOT EXISTS practice_sessions (
    id                   INTEGER PRIMARY KEY AUTOINCREMENT,
    bank_id              INTEGER REFERENCES question_banks(id) ON DELETE SET NULL,
    objective_total      INTEGER NOT NULL DEFAULT 0,
    objective_correct    INTEGER NOT NULL DEFAULT 0,
    objective_earned     REAL    NOT NULL DEFAULT 0,
    objective_max        REAL    NOT NULL DEFAULT 0,
    subjective_total     INTEGER NOT NULL DEFAULT 0,
    subjective_attempted INTEGER NOT NULL DEFAULT 0,
    created_at           TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    finished_at          TEXT
);

-- --------------------------- 作答明细 ---------------------------
CREATE TABLE IF NOT EXISTS practice_answers (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    session_id   INTEGER NOT NULL REFERENCES practice_sessions(id) ON DELETE CASCADE,
    question_id  INTEGER NOT NULL REFERENCES questions(id) ON DELETE CASCADE,
    answer_json  TEXT    NOT NULL DEFAULT '{}',
    is_objective INTEGER NOT NULL DEFAULT 1,
    attempted    INTEGER NOT NULL DEFAULT 0,
    is_correct   INTEGER NOT NULL DEFAULT 0,
    earned_score REAL    NOT NULL DEFAULT 0,
    max_score    REAL    NOT NULL DEFAULT 0
);

CREATE INDEX IF NOT EXISTS idx_answers_session ON practice_answers(session_id);

-- --------------------------- 主观题自评 ---------------------------
-- 主观题不评分、不计入总成绩，仅记录用户自评等级：0 未掌握 / 1 部分掌握 / 2 已掌握
CREATE TABLE IF NOT EXISTS subjective_assessments (
    session_id  INTEGER NOT NULL REFERENCES practice_sessions(id) ON DELETE CASCADE,
    question_id INTEGER NOT NULL REFERENCES questions(id) ON DELETE CASCADE,
    level       INTEGER NOT NULL DEFAULT 0,
    updated_at  TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    PRIMARY KEY (session_id, question_id)
);

-- --------------------------- 错题本 ---------------------------
CREATE TABLE IF NOT EXISTS wrong_questions (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    question_id   INTEGER NOT NULL UNIQUE REFERENCES questions(id) ON DELETE CASCADE,
    wrong_count   INTEGER NOT NULL DEFAULT 1,
    source        TEXT    NOT NULL DEFAULT 'practice',
    last_wrong_at TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    category      TEXT    NOT NULL DEFAULT '未分类',
    tags          TEXT    NOT NULL DEFAULT '[]'
);

-- --------------------------- 会话恢复状态 ---------------------------
CREATE TABLE IF NOT EXISTS session_state (
    session_id       INTEGER PRIMARY KEY REFERENCES practice_sessions(id) ON DELETE CASCADE,
    last_question_id INTEGER NOT NULL DEFAULT 0,
    updated_at       TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- --------------------------- 会话组卷（EX1 / EX2） ---------------------------
CREATE TABLE IF NOT EXISTS session_papers (
    session_id         INTEGER PRIMARY KEY REFERENCES practice_sessions(id) ON DELETE CASCADE,
    title              TEXT    NOT NULL DEFAULT '',
    question_ids       TEXT    NOT NULL DEFAULT '[]',
    time_limit_seconds INTEGER NOT NULL DEFAULT 0,
    started_at         TEXT    NOT NULL DEFAULT '',
    created_at         TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 组卷草稿：作答过程中随时保存，最终提交或超时结束时再统一评分入 practice_answers
CREATE TABLE IF NOT EXISTS paper_drafts (
    session_id  INTEGER NOT NULL REFERENCES practice_sessions(id) ON DELETE CASCADE,
    question_id INTEGER NOT NULL REFERENCES questions(id) ON DELETE CASCADE,
    answer_json TEXT    NOT NULL DEFAULT '{}',
    updated_at  TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    PRIMARY KEY (session_id, question_id)
);

-- --------------------------- 导入记录 ---------------------------
CREATE TABLE IF NOT EXISTS import_records (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    file_path    TEXT    NOT NULL,
    file_format  TEXT    NOT NULL DEFAULT '',
    page_count   INTEGER NOT NULL DEFAULT 0,
    question_cnt INTEGER NOT NULL DEFAULT 0,
    status       TEXT    NOT NULL DEFAULT 'ok',
    message      TEXT    NOT NULL DEFAULT '',
    imported_at  TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);
