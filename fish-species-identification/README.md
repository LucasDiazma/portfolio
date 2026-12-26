# Fish species identification from cormorant pellets

Project T38-P6, Machine Learning course, University of Tartu.

Predicts which fish species are present in a cormorant pellet from one photo of its bone fragments. The goal is to help researchers study the diet of cormorants without sorting every bone by hand.

## Data

`Project P6/` holds the material received from the partner:

- `Project P6 - data.xlsx`: number of bones per species for each pellet, with Estonian species names. The sheet `Männaklaid` has 131 pellets (training and validation) and `Tondirahu` has 9 (test).
- `Pellet samples/`: one photo per pellet.
- `Reference collection/`: photos of reference bones, not used by the models.

![Species distribution](docs/species_distribution.png)

## Results

Test set: the 9 pellets from the other colony, on the 6 species found there.

| Model | Accuracy | Weighted accuracy | Weighted F1 | Macro F1 |
|---|---|---|---|---|
| Majority baseline | 0.704 | 0.500 | 0.424 | 0.229 |
| ResNet18, no augmentation | 0.685 | 0.558 | 0.373 | 0.280 |
| ResNet18, cross-validated thresholds | 0.556 | 0.642 | 0.663 | 0.521 |
| Random Forest on ResNet50 features | 0.463 | 0.576 | 0.480 | 0.384 |
| **kNN on ResNet50 features** | 0.685 | **0.777** | **0.730** | **0.599** |
| Decision tree on pixels | **0.722** | 0.595 | 0.654 | 0.421 |
| kNN on pixels | 0.556 | 0.558 | 0.541 | 0.391 |
| PCA + kNN on pixels | 0.556 | 0.565 | 0.601 | 0.427 |

- `accuracy`: share of correct present / absent decisions.
- `weighted accuracy`: mean over species of (sensitivity + specificity) / 2.

## Files

| File | Content |
|---|---|
| `clean_data.ipynb` | Checks and cleans the Excel sheets and the photos, writes `cleaned/` |
| `P6_multilabel.ipynb` | Species selection, training, evaluation and heat maps, writes `runs/` |
| `cleaned/` | Cleaned tables, image inventory and list of data issues |
| `runs/` | Metrics, test predictions and weights of the final ResNet18 |
| `docs/` | Project plan, presentation and species distribution |

## Usage

```bash
pip install -r requirements.txt
jupyter lab
```

Run the notebooks from the root of the repository. A GPU is recommended for `P6_multilabel.ipynb`. The two notebooks are independent.

## Method

1. Keep the species present in at least 20 pellets of `Männaklaid` (7 species).
2. Split by pellet, so photos of the same pellet stay together.
3. Rotate each training photo by 0, 90, 180 and 270 degrees, with random crops, flips and colour changes for the final model.
4. Choose one threshold per species on out-of-fold predictions (5 folds).
5. Compare with classical models on ResNet50 features and on raw pixels.
6. Draw a heat map of the predicted species for each photo.

## Limitations

- With 9 test pellets, and only one containing `kiisk`, `must mudil` or `räim`, the test metrics are very noisy.
- The heat maps do not isolate any species yet: on the 5 photos shown, every region stays mixed.
- Photos are reduced to 128 px for the ResNet models, which loses small fragments.
