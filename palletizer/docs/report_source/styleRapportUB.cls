\NeedsTeXFormat{LaTeX2e}

\ProvidesClass{styleRapportUB}[2020/01/10, Style pour rapport, V1]

\LoadClass[11pt]{article}


\RequirePackage[utf8]{inputenc} 
\RequirePackage[T1]{fontenc}
\RequirePackage[authoryear]{natbib}
\RequirePackage[french]{babel}
\RequirePackage{hyperref}
\RequirePackage{url}
\RequirePackage{amsmath,amsfonts,amsbsy,amssymb,mathabx,amsthm,bbm,bm} 
\RequirePackage[french,lined,ruled,boxed,linesnumbered]{algorithm2e}
\RequirePackage[top=1.5cm, bottom=1.5cm, left=2cm, right=2cm, foot=1cm]{geometry}
\RequirePackage{graphicx}
\RequirePackage{array}
\RequirePackage{xcolor}
\RequirePackage{mdframed}
\definecolor{blueUB}{RGB}{0,157,224}
\definecolor{marronUB}{RGB}{68,58,49}

\newcommand{\@logo}{logo}

\newif\ifsanslogo
\sanslogofalse
\DeclareOption{nologo}{\sanslogotrue}

\ProcessOptions

% Tout d'abord je cree les variables utilisees par \maketitle avec leur valeur
% par defaut ...
\newcommand{\@college}{\empty}
\newcommand{\@uf}{\empty}
\newcommand{\@program}{\empty}
\newcommand{\@course}{\empty}
% ... ensuite je cree les commandes qui permettent a l'utilisateur de modifier
% le contenu de ces variables ...
\newcommand{\college}[1]{\renewcommand{\@college}{\textsf{#1}}}
\newcommand{\uf}[1]{\renewcommand{\@uf}{\textsf{#1}}}
\newcommand{\program}[1]{\renewcommand{\@program}{#1}}
\newcommand{\course}[1]{\renewcommand{\@course}{#1}}

\newcommand{\@schoolyear}{\the\year}
\newcommand{\schoolyear}[1]{\renewcommand{\@schoolyear}{#1}}

% Je redefinis maintenant la commande \maketitle.
\renewcommand{\maketitle}{
% Je ne veux pas qu'il y ait de figure ou de table avant le titre qui doit
% donc etre place en haut de la page ...
  \suppressfloats[t]
  \par
  \begin{center}
    \ifsanslogo
	\else
	\includegraphics[height=8\baselineskip]{\@logo}
	\fi
	
	\vspace{0.2cm}
    \par
    \textcolor{marronUB}{\Large{\@college}}
	\par
	\vspace{0.1cm}
    \textcolor{marronUB}{\LARGE{{\@uf}}}
	\par
	\vspace{3cm}
    \Huge\textbf{{\@title}}
	\par
	\vspace{1cm}
	\LARGE\@author
	\par
	\vfill
	% Bottom of the page
    \textcolor{blueUB}{\ \rule{0.9\linewidth}{1pt}}
	\par
    \textcolor{blueUB}{\LARGE{\textbf{\@program}}}
	\par
	\vspace{-0.1cm}  \textcolor{blueUB}{\large\@schoolyear}
	\par
	\vspace{0.3cm}
    \textcolor{blueUB}{\Large{\textbf{\@course}}}
    \textcolor{blueUB}{\ \rule{0.9\linewidth}{1pt}}
    \par
	\vspace{2cm}
    %\small{\@date}
  \end{center}
  % on ne numérote pas la page
  \thispagestyle{empty}
  % Il faut placer les eventuelles notes de bas de page.  
  \@thanks
  % on passe à la page suivante
  \clearpage
   
  % C'est fini je peux vider les variables utilisees.
  \global\let\thanks\relax
  \global\let\@thanks\@empty
  \global\let\maketitle\relax
  \global\let\@maketitle\relax
  \global\let\date\relax
  \global\let\@date\@empty
  \global\let\and\relax
  \global\let\@college\@empty
  \global\let\college\relax
  \global\let\@uf\@empty
  \global\let\uf\relax
  \global\let\@program\@empty
  \global\let\program\relax
  \global\let\@course\@empty
  \global\let\course\relax
}

