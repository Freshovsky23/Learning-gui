import os
from fastapi import FastAPI, HTTPException
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel
import psycopg
from psycopg.rows import dict_row

DATABASE_URL = os.getenv(
    "DATABASE_URL",
    "postgresql://quizuser:quizpass@db:5432/quizdb",
)

app = FastAPI(title="QuizApp API")

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"],
)


class QuestionPayload(BaseModel):
    question_text: str
    image_base64: str = ""
    answers: list[str]
    correct_indices: list[int]
    explanation: str = ""


class TestCreatePayload(BaseModel):
    title: str
    category: str = "Ogólne"
    questions: list[QuestionPayload]


def get_conn():
    return psycopg.connect(DATABASE_URL, row_factory=dict_row)


@app.get("/health")
def health():
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute("SELECT 1")
    return {"status": "ok"}


@app.get("/tests")
def list_tests():
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute("SELECT id, title, category FROM tests ORDER BY id")
            tests = cur.fetchall()

            result = []
            for t in tests:
                cur.execute(
                    """
                    SELECT id, question_text, image_base64, explanation
                    FROM questions
                    WHERE test_id = %s
                    ORDER BY id
                    """,
                    (t["id"],),
                )
                questions = cur.fetchall()

                q_list = []
                for q in questions:
                    cur.execute(
                        """
                        SELECT answer_text, is_correct
                        FROM answers
                        WHERE question_id = %s
                        ORDER BY id
                        """,
                        (q["id"],),
                    )
                    ans_rows = cur.fetchall()
                    answers = [a["answer_text"] for a in ans_rows]
                    correct_indices = [
                        i for i, a in enumerate(ans_rows) if a["is_correct"]
                    ]
                    q_list.append(
                        {
                            "id": str(q["id"]),
                            "question_text": q["question_text"],
                            "image_base64": q["image_base64"],
                            "answers": answers,
                            "correct_indices": correct_indices,
                            "explanation": q["explanation"],
                        }
                    )

                result.append(
                    {
                        "id": str(t["id"]),
                        "title": t["title"],
                        "category": t["category"],
                        "questions": q_list,
                    }
                )
            return result


@app.post("/tests", status_code=201)
def create_test(payload: TestCreatePayload):
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute(
                "INSERT INTO tests (title, category) VALUES (%s, %s) RETURNING id",
                (payload.title, payload.category),
            )
            test_id = cur.fetchone()["id"]

            for q in payload.questions:
                cur.execute(
                    """
                    INSERT INTO questions (test_id, question_text, image_base64, explanation)
                    VALUES (%s, %s, %s, %s)
                    RETURNING id
                    """,
                    (test_id, q.question_text, q.image_base64, q.explanation),
                )
                q_id = cur.fetchone()["id"]
                correct_set = set(q.correct_indices)

                for idx, ans_text in enumerate(q.answers):
                    cur.execute(
                        """
                        INSERT INTO answers (question_id, answer_text, is_correct)
                        VALUES (%s, %s, %s)
                        """,
                        (q_id, ans_text, idx in correct_set),
                    )

    return {"id": str(test_id), "title": payload.title, "category": payload.category}


@app.put("/tests/{test_id}")
def update_test(test_id: int, payload: TestCreatePayload):
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute(
                "UPDATE tests SET title = %s, category = %s WHERE id = %s RETURNING id",
                (payload.title, payload.category, test_id),
            )
            if not cur.fetchone():
                raise HTTPException(status_code=404, detail="Test not found")

            cur.execute("DELETE FROM questions WHERE test_id = %s", (test_id,))

            for q in payload.questions:
                cur.execute(
                    """
                    INSERT INTO questions (test_id, question_text, image_base64, explanation)
                    VALUES (%s, %s, %s, %s)
                    RETURNING id
                    """,
                    (test_id, q.question_text, q.image_base64, q.explanation),
                )
                q_id = cur.fetchone()["id"]
                correct_set = set(q.correct_indices)

                for idx, ans_text in enumerate(q.answers):
                    cur.execute(
                        """
                        INSERT INTO answers (question_id, answer_text, is_correct)
                        VALUES (%s, %s, %s)
                        """,
                        (q_id, ans_text, idx in correct_set),
                    )

    return {"id": str(test_id), "status": "updated"}


@app.delete("/tests/{test_id}")
def delete_test(test_id: int):
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute("DELETE FROM tests WHERE id = %s RETURNING id", (test_id,))
            deleted = cur.fetchone()
            if not deleted:
                raise HTTPException(status_code=404, detail="Test not found")
    return {"deleted_id": str(test_id)}