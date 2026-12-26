import numpy as np
import pandas as pd
from sklearn.compose import ColumnTransformer
from sklearn.impute import SimpleImputer
from sklearn.metrics import accuracy_score, balanced_accuracy_score, f1_score, roc_auc_score
from sklearn.model_selection import StratifiedGroupKFold
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import OneHotEncoder
from xgboost import XGBClassifier

RAW_PATH = "data/diabetic_data.csv"
MAX_MISSING_RATE = 0.5
TARGETS = {
    "binary": {"NO": 0, "<30": 1, ">30": 1},
    "three_class": {"NO": 0, "<30": 1, ">30": 2},
}
XGB_PARAMS = {
    "n_estimators": 800,
    "learning_rate": 0.15,
    "max_depth": 5,
    "subsample": 0.8,
    "colsample_bytree": 0.8,
    "tree_method": "hist",
}


def load_raw(path=RAW_PATH):
    return pd.read_csv(path, low_memory=False).replace("?", np.nan)


def split_by_patient(raw, seed=42):
    outcome = raw["readmitted"].map(TARGETS["three_class"])
    patients = raw["patient_nbr"]

    fold = np.empty(len(raw), dtype=int)
    folds = StratifiedGroupKFold(n_splits=10, shuffle=True, random_state=seed)
    for number, (_, rows) in enumerate(folds.split(raw, outcome, patients)):
        fold[rows] = number

    train = np.flatnonzero(fold >= 3)
    held_out = np.flatnonzero(fold < 3)
    halves = StratifiedGroupKFold(n_splits=2, shuffle=True, random_state=seed + 1)
    val, test = next(halves.split(held_out, outcome.iloc[held_out], patients.iloc[held_out]))
    return {"train": train, "val": held_out[val], "test": held_out[test]}


def make_preprocessor(features):
    categorical = features.select_dtypes(exclude="number").columns.tolist()
    encoder = make_pipeline(
        SimpleImputer(strategy="constant", fill_value="Unknown"),
        OneHotEncoder(handle_unknown="ignore"),
    )
    return ColumnTransformer([("categorical", encoder, categorical)], remainder="passthrough")


def prepare(raw, splits):
    features = raw.drop(columns=["readmitted", "encounter_id", "patient_nbr"])
    missing = features.iloc[splits["train"]].isna().mean()
    features = features.loc[:, missing <= MAX_MISSING_RATE]

    preprocessor = make_preprocessor(features)
    preprocessor.fit(features.iloc[splits["train"]])
    return {name: preprocessor.transform(features.iloc[rows]) for name, rows in splits.items()}


def make_xgboost(**overrides):
    return XGBClassifier(**{**XGB_PARAMS, **overrides}, random_state=42, n_jobs=-1)


def evaluate(model, x, y):
    predicted = model.predict(x)
    probabilities = model.predict_proba(x)
    if probabilities.shape[1] == 2:
        auc = roc_auc_score(y, probabilities[:, 1])
    else:
        auc = roc_auc_score(y, probabilities, multi_class="ovr", average="macro")
    return {
        "accuracy": accuracy_score(y, predicted),
        "balanced_accuracy": balanced_accuracy_score(y, predicted),
        "macro_f1": f1_score(y, predicted, average="macro"),
        "roc_auc": auc,
    }
