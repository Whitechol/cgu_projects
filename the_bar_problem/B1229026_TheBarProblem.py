import numpy as np
import matplotlib.pyplot as plt
import random

# -------------------------
# 參數設定
N = 100
threshold = 60
T = 100
history_init_len = 10
k = 3
np.random.seed(42)
random.seed(42)

# -------------------------
# predictor函數池
def pred_last(h): return h[-1]

def pred_min(h, w=5): return int(np.min(h[-min(w, len(h)):]))

def pred_mavg(h, w=4): return int(np.mean(h[-min(w, len(h)):]))

def pred_trend(h, w=8):
    w = min(w, len(h))
    if w < 2: return h[-1]
    x = np.arange(w)
    y = np.array(h[-w:])
    m, b = np.polyfit(x, y, 1)
    return int(np.clip(m*w + b, 0, N))

def pred_cycle(h, w=2):
    return h[-w] if len(h) >= w else h[-1]

def pred_mirror(h, w=1, mid=50):
    return mid*2 - h[-w]

predictor_pool = [
    (lambda h: pred_last(h), "last"),
    (lambda h: pred_min(h, 2), "min2"),
    (lambda h: pred_min(h, 3), "min3"),
    (lambda h: pred_min(h, 5), "min5"),
    (lambda h: pred_min(h, 7), "min7"),
    (lambda h: pred_mavg(h, 2), "mavg2"),
    (lambda h: pred_mavg(h, 3), "mavg3"),
    (lambda h: pred_mavg(h, 5), "mavg5"),
    (lambda h: pred_mavg(h, 7), "mavg7"),
    (lambda h: pred_trend(h, 5), "trend5"),
    (lambda h: pred_trend(h, 6), "trend6"),
    (lambda h: pred_trend(h, 8), "trend8"),
    (lambda h: pred_trend(h, 10), "trend10"),
    (lambda h: pred_cycle(h, 2), "cycle2"),
    (lambda h: pred_cycle(h, 3), "cycle3"),
    (lambda h: pred_cycle(h, 4), "cycle4"),
    (lambda h: pred_cycle(h, 5), "cycle5"),
    (lambda h: pred_mirror(h, 1, 50), "mirror1"),
    (lambda h: pred_mirror(h, 2, 50), "mirror2"),
    (lambda h: pred_mirror(h, 1, 60), "mirror1_60"),
    (lambda h: pred_mirror(h, 1, 60), "mirror1_60"),
]

# -------------------------
# Agent 類別
class Agent:
    def __init__(self, id, k, predictor_pool):
        self.id = id
        self.predictors = [random.choice(predictor_pool) for _ in range(k)]
        self.scores = np.zeros(len(self.predictors))   # 分數系統

    def predict(self, history):
        # 選分數最高的 predictor
        idx = np.argmax(self.scores)
        func, name = self.predictors[idx]
        pred = int(np.clip(func(history), 0, N))
        self.active_idx = idx
        self.active_name = name
        return pred
    def decide(self, pred):
        return pred <= threshold

    def update_scores(self, actual, history):
        actual_overcrowded = actual > threshold  # True: 太多人, False: 人少
        for i, (func, name) in enumerate(self.predictors):
            p = int(np.clip(func(history), 0, N))
            pred_overcrowded = p > threshold
            # 預測對（方向一致）→ 加 1，否則不變
            if pred_overcrowded == actual_overcrowded:
                self.scores[i] += 1
            else:
                self.scores[i] += 0

# -------------------------
# 初始化
history = list(np.random.randint(50, 70, size=history_init_len))
agents = [Agent(i, k, predictor_pool) for i in range(N)]
attendance_record = []

# -------------------------
# 模擬主迴圈
for t in range(T):
    preds = [agent.predict(history) for agent in agents]
    goes = [agent.decide(pred) for agent, pred in zip(agents, preds)]
    actual_attendance = sum(goes)
    attendance_record.append(actual_attendance)

    for agent in agents:
        agent.update_scores(actual_attendance, history)
    history.append(actual_attendance)
    if len(history) > 500:
        history = history[-500:]

# -------------------------
# 結果繪圖
plt.figure(figsize=(10,4))
plt.plot(attendance_record, label="attendance", lw=1.0)
plt.ylim(0, 100)
plt.axhline(threshold, color="gray", ls="--", label=f"threshold={threshold}")
plt.xlabel("week")
plt.ylabel("attendance")
plt.title(f"Bar Problem (Score-based predictors) (N={N}, threshold={threshold})")
plt.legend()
plt.tight_layout()
plt.show()