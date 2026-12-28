using System.Runtime.CompilerServices;

// The engine layers use a few internals, like the reused result for a blocked [PurrFiltered] call
[assembly: InternalsVisibleTo("PurrNet.PurrFanity")]
[assembly: InternalsVisibleTo("PurrNet.PurrFanity.Editor")]
