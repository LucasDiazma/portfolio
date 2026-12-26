# Hospital readmission prediction

Noah Cuau and Lucas Diaz (group F10), Introduction to Data Science, University of Tartu.

Predicts whether a diabetic patient will be readmitted to hospital, and when, to help prioritise patient follow-up. The data covers 101,766 hospital stays of 71,518 patients in 130 US hospitals between 1999 and 2008.

## Results

Test set, with patients never seen during training. Macro F1 is the main metric because the classes are imbalanced.

| Task | Model | Accuracy | Macro F1 | ROC AUC |
|---|---|---|---|---|
| Readmitted or not | Majority baseline | 0.539 | 0.350 | 0.500 |
| Readmitted or not | **XGBoost** | **0.657** | **0.651** | **0.709** |
| No, < 30 days, > 30 days | Majority baseline | 0.539 | 0.234 | 0.500 |
| No, < 30 days, > 30 days | Random Forest | 0.576 | 0.334 | 0.679 |
| No, < 30 days, > 30 days | KNN | 0.550 | 0.352 | 0.601 |
| No, < 30 days, > 30 days | Logistic Regression | 0.585 | 0.392 | 0.656 |
| No, < 30 days, > 30 days | **XGBoost** | **0.599** | **0.422** | **0.684** |

![Three-class models on the test set](figures/three_class_model_comparison.png)

## Files

| File | Content |
|---|---|
| `main.ipynb` | Final pipeline: split, preprocessing, model comparison, figures |
| `readmission.py` | Loading, split by patient, preprocessing, metrics |
| `cleaning.ipynb` | Missing values and encoding, writes the CSV files used by `models.ipynb` |
| `models.ipynb` | First experiments and hyperparameter search, kept for reference |
| `reports/IDS2026_HW10.ipynb` | Course homework, as submitted. Its scores come from an earlier split by hospital stay |
| `data/` | Raw data and code descriptions |
| `figures/` | Figures written by `main.ipynb` |

## Usage

```bash
pip install -r requirements.txt
jupyter lab
```

Run `main.ipynb` from the root of the repository. `cleaning.ipynb` is only needed before `models.ipynb`.

## Method

- **Split**: 70 / 15 / 15, stratified on the outcome and grouped by patient, so the same patient never appears in two sets.
- **Preprocessing**: columns with more than 50 % of missing values in the training set are dropped (`weight`, `max_glu_serum`, `A1Cresult`), and categorical columns are one-hot encoded. Everything is fitted on the training set.
- **Models**: majority baseline, KNN, logistic regression, random forest, XGBoost.

## Limitations

- For `A1Cresult` and `max_glu_serum`, "missing" means that the test was not performed.
- 1,652 stays end with the death of the patient and cannot lead to a readmission. They are still in the data.
- There is no hospital identifier, so differences between hospitals cannot be modelled.
- The model misses about 43 % of the readmissions in the binary task. It can support a decision, not make it.

## Data source

[Diabetes 130-US hospitals for years 1999-2008](https://archive.ics.uci.edu/dataset/296/diabetes+130-us+hospitals+for+years+1999-2008), UCI Machine Learning Repository.
